#include "client_network.h"

#include <chrono>
#include <cstring>
#include <sstream>
#include <iostream>
#include <utility>
#include <vector>

namespace net
{

ClientNetwork::ClientNetwork()
    : commandSocket_(context_.context(), zmq::socket_type::req)
    , snapshotSocket_(context_.context(), zmq::socket_type::sub)
    , running_(false)
    , connected_(false)
{
}

ClientNetwork::~ClientNetwork()
{
    disconnect();
}

bool ClientNetwork::discoverAndRegister(const std::string& discoveryEndpoint,
                                        const std::string& p2pPublishAddr,
                                        std::string& outGameServerCommandAddr,
                                        std::string& outGameServerSnapshotAddr,
                                        std::map<int, std::string>& outRoster)
{
    zmq::socket_t discoverySocket(context_.context(), zmq::socket_type::req);
    std::cout << "[Discovery] Connecting to discovery server at " << discoveryEndpoint << std::endl;
    discoveryEndpoint_ = discoveryEndpoint;
    discoverySocket.connect(discoveryEndpoint);

    std::string register_cmd = "REGISTER " + (p2pPublishAddr.empty() ? "none" : p2pPublishAddr);
    std::cout << "[Discovery] Sending registration: '" << register_cmd << "'" << std::endl;

    discoverySocket.send(zmq::buffer(register_cmd));

    zmq::message_t reply;
    if (!discoverySocket.recv(reply, zmq::recv_flags::none))
    {
        std::cerr << "[Discovery] Failed to receive reply from discovery server." << std::endl;
        return false;
    }

    std::string reply_str = reply.to_string();
    std::cout << "[Discovery] Received reply: " << reply_str << std::endl;

    auto parts = split(reply_str, ' ');
    if (parts.size() < 4 || parts[0] != "ID" || parts[2] != "ROSTER") {
        std::cerr << "[Discovery] Malformed response from server." << std::endl;
        return false;
    }

    try {
        discoveryId_ = std::stoi(parts[1]);
        std::cout << "[Discovery] Assigned Discovery ID: " << discoveryId_ << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "[Discovery] Failed to parse assigned ID: " << e.what() << std::endl;
        return false;
    }

    if (!parseRoster(parts[3], roster_)) {
        std::cerr << "[Discovery] Failed to parse roster." << std::endl;
        return false;
    }

    outRoster = roster_;

    outGameServerCommandAddr = "tcp://localhost:5555";
    outGameServerSnapshotAddr = "tcp://localhost:5556";

    std::cout << "[Discovery] Successfully registered. Roster size: " << roster_.size() << std::endl;
    for (const auto& [id, addr] : roster_) {
        std::cout << "  - Peer " << id << ": " << addr << std::endl;
    }

    return true;
}

std::vector<std::string> ClientNetwork::split(const std::string& s, char delimiter) {
    std::vector<std::string> tokens;
    std::string token;
    std::istringstream tokenStream(s);
    while (std::getline(tokenStream, token, delimiter)) {
        tokens.push_back(token);
    }
    return tokens;
}

bool ClientNetwork::parseRoster(const std::string& rosterStr, std::map<int, std::string>& roster) {
    roster.clear();
    auto pairs = split(rosterStr, ',');
    for (const auto& pair_str : pairs) {
        size_t first_colon = pair_str.find(':');
        if (first_colon == std::string::npos) {
            continue;
        }
        try {
            int id = std::stoi(pair_str.substr(0, first_colon));
            std::string addr = pair_str.substr(first_colon + 1);
            roster[id] = addr;
        } catch (const std::exception& e) {
            std::cerr << "[Discovery] Failed to parse roster entry: " << pair_str << " (" << e.what() << ")" << std::endl;
        }
    }
    return true;
}

bool ClientNetwork::pollRosterUpdate(std::vector<std::string>& outNewPeers)
{
    if (discoveryEndpoint_.empty()) {
        return false;
    }

    zmq::socket_t discoverySocket(context_.context(), zmq::socket_type::req);
    discoverySocket.connect(discoveryEndpoint_);
    const std::string get_roster_cmd = "GET_ROSTER";
    discoverySocket.send(zmq::buffer(get_roster_cmd));

    zmq::message_t reply;
    if (!discoverySocket.recv(reply, zmq::recv_flags::none)) {
        return false;
    }

    std::string reply_str = reply.to_string();
    auto parts = split(reply_str, ' ');
    if (parts.size() != 2 || parts[0] != "ROSTER") {
        return false;
    }

    std::map<int, std::string> newRoster;
    if (!parseRoster(parts[1], newRoster)) {
        return false;
    }

    for (const auto& [id, addr] : newRoster) {
        if (roster_.find(id) == roster_.end()) {
            if (id != discoveryId_ && addr != "none") {
                std::cout << "[Discovery] Found new peer " << id << " at " << addr << std::endl;
                outNewPeers.push_back(addr);
            }
        }
    }

    if (!outNewPeers.empty()) {
        roster_ = newRoster;
    }

    return true;
}

PlayerId ClientNetwork::connect(const std::string& commandEndpoint, const std::string& snapshotEndpoint)
{
    disconnect();

    commandSocket_ = zmq::socket_t(context_.context(), zmq::socket_type::req);
    
    std::cout << "[Connect] Performing handshake with " << commandEndpoint << std::endl;
    commandSocket_.connect(commandEndpoint);
    commandSocket_.set(zmq::sockopt::rcvtimeo, 2000);
    commandSocket_.set(zmq::sockopt::sndtimeo, 2000);

    snapshotSocket_ = zmq::socket_t(context_.context(), zmq::socket_type::sub);
    snapshotSocket_.connect(snapshotEndpoint);
    snapshotSocket_.set(zmq::sockopt::subscribe, "");
    snapshotSocket_.set(zmq::sockopt::rcvtimeo, 10);

    commandEndpoint_ = commandEndpoint;
    snapshotEndpoint_ = snapshotEndpoint;
    connected_ = true;

    PlayerCommand registerCommand{};
    registerCommand.type = CommandType::Register;
    registerCommand.frame = 0;

    zmq::message_t request(sizeof(PlayerCommand));
    std::memcpy(request.data(), &registerCommand, sizeof(PlayerCommand));
    if (!commandSocket_.send(request, zmq::send_flags::none))
    {
        connected_ = false;
        return {};
    }

    zmq::message_t reply;
    if (!commandSocket_.recv(reply, zmq::recv_flags::none))
    {
        connected_ = false;
        std::cerr << "[Connect] Did not receive handshake reply from server." << std::endl;
        return {};
    }

    std::string reply_str = reply.to_string();
    auto parts = split(reply_str, ' ');
    if (parts.size() != 4 || parts[0] != "ID" || parts[2] != "PORT") {
        std::cerr << "[Connect] Received malformed handshake reply: " << reply_str << std::endl;
        connected_ = false;
        return {};
    }

    playerId_.value = std::stoi(parts[1]);
    std::string dedicatedEndpoint = parts[3];

    std::cout << "[Connect] Handshake successful. Assigned PlayerID: " << playerId_.value << std::endl;
    std::cout << "[Connect] Reconnecting to dedicated port: " << dedicatedEndpoint << std::endl;

    commandSocket_.disconnect(commandEndpoint);
    commandSocket_.connect(dedicatedEndpoint);

    if (!commandSocket_.send(zmq::buffer("HELLO"), zmq::send_flags::none)) {
        std::cerr << "[Connect] Failed to send HELLO to dedicated port." << std::endl;
        return {};
    }
    if (!commandSocket_.recv(reply, zmq::recv_flags::none)) {
        std::cerr << "[Connect] Failed to receive OK from dedicated port." << std::endl;
        return {};
    }

    running_ = true;
    snapshotThread_ = std::thread([this]() { snapshotThreadFn(); });

    return playerId_;
}

void ClientNetwork::disconnect()
{
    if (connected_ && playerId_.value != 0 && commandSocket_.handle())
    {
        PlayerCommand unregister{};
        unregister.type = CommandType::Unregister;
        unregister.frame = 0;
        unregister.playerId = playerId_;

        zmq::message_t request(sizeof(PlayerCommand));
        std::memcpy(request.data(), &unregister, sizeof(PlayerCommand));
        try
        {
            auto sent = commandSocket_.send(request, zmq::send_flags::none);
            if (sent)
            {
                zmq::message_t ack;
                commandSocket_.recv(ack, zmq::recv_flags::none);
            }
        }
        catch (const zmq::error_t& e)
        {
            std::cerr << "ZMQ unregister error: " << e.what() << std::endl;
        }
    }

    running_ = false;

    if (commandSocket_.handle())
    {
        commandSocket_.close();
    }
    if (snapshotSocket_.handle())
    {
        snapshotSocket_.close();
    }

    if (snapshotThread_.joinable())
    {
        snapshotThread_.join();
    }

    connected_ = false;
    playerId_ = {};
}

bool ClientNetwork::sendCommand(const PlayerCommand& command)
{
    if (!connected_ || playerId_.value == 0)
    {
        return false;
    }
    zmq::message_t request(sizeof(PlayerCommand));
    std::memcpy(request.data(), &command, sizeof(PlayerCommand));
    try
    {
        auto sendResult = commandSocket_.send(request, zmq::send_flags::none);
        if (!sendResult)
        {
            return false;
        }

        zmq::message_t ack;
        if (!commandSocket_.recv(ack, zmq::recv_flags::none)) {
            return false;
        }
        return true;

    }
    catch (const zmq::error_t& e)
    {
        std::cerr << "ZMQ sendCommand error: " << e.what() << std::endl;
        connected_ = false;
        return false;
    }
}

SimulationSnapshot ClientNetwork::latestSnapshot() const
{
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    return latestSnapshot_;
}

void ClientNetwork::snapshotThreadFn()
{
    while (running_)
    {
        zmq::message_t message;
        try
        {
            if (!snapshotSocket_.recv(message, zmq::recv_flags::none))
            {
                continue;
            }
        }
        catch (const zmq::error_t& e)
        {
            std::cerr << "ZMQ snapshot error: " << e.what() << std::endl;
            return;
        }

        const std::uint8_t* data = static_cast<const std::uint8_t*>(message.data());
        const std::size_t size = message.size();
        std::size_t offset = 0;

        if (size < sizeof(std::uint64_t))
        {
            continue;
        }

        SimulationSnapshot snapshot;
        if (size < sizeof(snapshot.frame)) {
            continue;
        }

        std::memcpy(&snapshot.frame, data + offset, sizeof(snapshot.frame));
        offset += sizeof(snapshot.frame);

        if (offset + sizeof(std::uint32_t) > size)
        {
            continue;
        }
        std::uint32_t playerCount = 0;
        std::memcpy(&playerCount, data + offset, sizeof(playerCount));
        offset += sizeof(playerCount);

        snapshot.players.resize(playerCount);
        for (std::uint32_t i = 0; i < playerCount; ++i)
        {
            if (offset + sizeof(PlayerState) > size)
            {
                snapshot.players.resize(i);
                break;
            }
            std::memcpy(&snapshot.players[i], data + offset, sizeof(PlayerState));
            offset += sizeof(PlayerState);
        }

        if (offset + sizeof(std::uint32_t) > size)
        {
            continue;
        }
        std::uint32_t envCount = 0;
        std::memcpy(&envCount, data + offset, sizeof(envCount));
        offset += sizeof(envCount);

        snapshot.environment.resize(envCount);
        for (std::uint32_t i = 0; i < envCount; ++i)
        {
            if (offset + sizeof(EnvironmentState) > size)
            {
                snapshot.environment.resize(i);
                break;
            }
            std::memcpy(&snapshot.environment[i], data + offset, sizeof(EnvironmentState));
            offset += sizeof(EnvironmentState);
        }

        if (offset + sizeof(std::uint32_t) <= size)
        {
            std::uint32_t removedCount = 0;
            std::memcpy(&removedCount, data + offset, sizeof(removedCount));
            offset += sizeof(removedCount);

            snapshot.disconnectedPlayers.resize(removedCount);
            for (std::uint32_t i = 0; i < removedCount; ++i)
            {
                if (offset + sizeof(PlayerId) > size)
                {
                    snapshot.disconnectedPlayers.resize(i);
                    break;
                }
                std::memcpy(&snapshot.disconnectedPlayers[i], data + offset, sizeof(PlayerId));
                offset += sizeof(PlayerId);
            }
        }

        if (offset + sizeof(std::uint32_t) <= size)
        {
            std::uint32_t eventCount = 0;
            std::memcpy(&eventCount, data + offset, sizeof(eventCount));
            offset += sizeof(eventCount);

            snapshot.events.resize(eventCount);
            for (std::uint32_t i = 0; i < eventCount; ++i)
            {
                if (offset + sizeof(events::NetworkEventPacket) > size)
                {
                    snapshot.events.resize(i);
                    break;
                }
                std::memcpy(&snapshot.events[i], data + offset, sizeof(events::NetworkEventPacket));
                offset += sizeof(events::NetworkEventPacket);
            }
        }

        {
            std::lock_guard<std::mutex> lock(snapshotMutex_);
            latestSnapshot_ = snapshot;
        }
    }
}

}
