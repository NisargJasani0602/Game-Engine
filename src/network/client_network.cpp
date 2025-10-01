#include "client_network.h"

#include <chrono>
#include <cstring>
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

PlayerId ClientNetwork::connect(const std::string& commandEndpoint, const std::string& snapshotEndpoint)
{
    disconnect();

    commandSocket_ = zmq::socket_t(context_.context(), zmq::socket_type::req);
    snapshotSocket_ = zmq::socket_t(context_.context(), zmq::socket_type::sub);

    commandSocket_.connect(commandEndpoint);
    commandSocket_.set(zmq::sockopt::rcvtimeo, 50);
    commandSocket_.set(zmq::sockopt::sndtimeo, 10);
    commandSocket_.set(zmq::sockopt::req_relaxed, 1);
    commandSocket_.set(zmq::sockopt::req_correlate, 1);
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
    if (!commandSocket_.recv(reply, zmq::recv_flags::none) || reply.size() != sizeof(CommandReply))
    {
        connected_ = false;
        return {};
    }

    CommandReply commandReply{};
    std::memcpy(&commandReply, reply.data(), sizeof(CommandReply));
    playerId_ = commandReply.playerId;
    dedicatedEndpoint_ = commandReply.dedicatedEndpoint;
    if (playerId_.value == 0)
    {
        connected_ = false;
        return {};
    }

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

        zmq::message_t reply;
        auto recvResult = commandSocket_.recv(reply, zmq::recv_flags::none);
        if (!recvResult || reply.size() != sizeof(CommandReply))
        {
            return false;
        }
        return true;
    }
    catch (const zmq::error_t& e)
    {
        std::cerr << "ZMQ sendCommand error: " << e.what() << std::endl;
        connected_ = false;
        try
        {
            commandSocket_.close();
            snapshotSocket_.close();
            commandSocket_ = zmq::socket_t(context_.context(), zmq::socket_type::req);
            snapshotSocket_ = zmq::socket_t(context_.context(), zmq::socket_type::sub);
        }
        catch (...) {}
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
