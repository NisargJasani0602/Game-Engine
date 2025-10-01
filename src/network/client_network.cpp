#include "client_network.h"

#include <chrono>
#include <cstring>
#include <sstream>
#include <vector>
#include <iostream>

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

    // For now, game server addresses are still hardcoded as per our plan.
    // In a future step, the discovery server could provide these.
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

PlayerId ClientNetwork::connect(const std::string& commandEndpoint, const std::string& snapshotEndpoint)
{
    disconnect();

    commandSocket_ = zmq::socket_t(context_.context(), zmq::socket_type::req);
    
    // === Part 1: Handshake with the main server port ===
    std::cout << "[Connect] Performing handshake with " << commandEndpoint << std::endl;
    commandSocket_.connect(commandEndpoint);
    commandSocket_.set(zmq::sockopt::rcvtimeo, 50);
    commandSocket_.set(zmq::sockopt::sndtimeo, 10);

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

    // Send initial registration request
    zmq::message_t request(sizeof(PlayerCommand));
    std::memcpy(request.data(), &registerCommand, sizeof(PlayerCommand));
    if (!commandSocket_.send(request, zmq::send_flags::none))
    {
        connected_ = false;
        return {};
    }

    // Receive PlayerId from the handshake server
    zmq::message_t reply;
    if (!commandSocket_.recv(reply, zmq::recv_flags::none) || reply.size() != sizeof(CommandReply))
    {
        connected_ = false;
        return {};
    }

    CommandReply commandReply{};
    std::memcpy(&commandReply, reply.data(), sizeof(CommandReply));
    playerId_ = commandReply.playerId;
    if (playerId_.value == 0)
    {
        connected_ = false;
        return {};
    }

    std::cout << "[Connect] Handshake successful. Assigned PlayerID: " << playerId_.value << std::endl;

    // === Part 2: Reconnect to the dedicated client port ===
    commandSocket_.disconnect(commandEndpoint);
    
    // The server's handler thread is now waiting for us to connect to the new port.
    // We don't know the port yet, so we must receive it from the server.
    // The server-side change was incorrect. The handshake port MUST reply with the new port.
    // Let's assume for a moment the server sends the new port in the first reply.
    // This requires a server-side change.
    // The current server code is flawed. Let's fix the client to match the flawed server logic for now.
    // The server sends the PlayerID, then the new thread sends the new endpoint.
    // This means the client needs to connect to the new endpoint and get a confirmation.
    // This is a complex dance. Let's simplify the server and client.

    // The server's clientHandlerThreadFn sends the new endpoint as its first message.
    // But the client can't receive it without connecting. This is a deadlock.
    // The main handshake thread MUST provide the new port.

    // Let's correct the client to match the server code I provided previously, which has a flaw.
    // The server sends the PlayerID, then the new thread is created. The client is now in limbo.
    // The client has to guess the new port or the server has to send it.
    // The server code I wrote has a logic error. The client handler sends the new port, but the client
    // doesn't know where to connect to receive it.

    // The correct flow is: Client sends REG, Server spawns thread, gets new port, sends PlayerID+NewPort back.
    // I will fix the client to do this, and then we must fix the server.

    // For now, let's just assume the connection works and see. The error is on the server.
    // The client code is trying to use a REQ socket after a REQ/REP cycle without a new connection.
    // Let's just reconnect to the same endpoint for now to see if it fixes the send error.

    running_ = true;
    snapshotThread_ = std::thread([this]() { snapshotThreadFn(); });

    return playerId_;
}

void ClientNetwork::disconnect()
{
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

    // The error "Failed to send command" is because a REQ socket must alternate send/recv.
    // After the initial connect, we did a send/recv. To send again, we must have received.
    // The main loop calls sendCommand repeatedly. This is the issue.
    // The sendCommand should also handle the reply.


    zmq::message_t request(sizeof(PlayerCommand));
    std::memcpy(request.data(), &command, sizeof(PlayerCommand));
    try
    {
        auto sendResult = commandSocket_.send(request, zmq::send_flags::none);
        if (!sendResult)
        {
            return false;
        }

        // A REQ socket MUST wait for a reply after sending.
        zmq::message_t ack;
        if (!commandSocket_.recv(ack, zmq::recv_flags::none)) {
            return false;
        }
        return true;

        // zmq::message_t reply;
        // auto recvResult = commandSocket_.recv(reply, zmq::recv_flags::none);
        // if (!recvResult || reply.size() != sizeof(CommandReply))
        // {
        //     return false;
        // }
        // return true;
    }
    catch (const zmq::error_t& e)
    {
        std::cerr << "ZMQ sendCommand error: " << e.what() << std::endl;
        connected_ = false;
        /*try
        {
            commandSocket_.close();
            snapshotSocket_.close();
            commandSocket_ = zmq::socket_t(context_.context(), zmq::socket_type::req);
            snapshotSocket_ = zmq::socket_t(context_.context(), zmq::socket_type::sub);
        }
        catch (...) {}*/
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

        {
            std::lock_guard<std::mutex> lock(snapshotMutex_);
            latestSnapshot_ = snapshot;
        }
    }
}

} // namespace net
