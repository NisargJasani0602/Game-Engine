#include "server_network.h"

#include <cstring>
#include <iostream>
#include <mutex>

namespace net
{

ServerNetwork::ServerNetwork()
    : commandSocket_(context_.context(), zmq::socket_type::rep)
    , snapshotSocket_(context_.context(), zmq::socket_type::pub)
    , running_(false)
{
}

ServerNetwork::~ServerNetwork()
{
    stop();
}

void ServerNetwork::start(const std::string& commandEndpoint, const std::string& snapshotEndpoint)
{
    running_ = true;
    commandSocket_.bind(commandEndpoint);
    commandSocket_.set(zmq::sockopt::rcvtimeo, 10);
    snapshotSocket_.bind(snapshotEndpoint);

    commandThread_ = std::thread([this]() { commandThreadFn(); });
}

void ServerNetwork::stop()
{
    if (!running_)
    {
        return;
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

    if (commandThread_.joinable())
    {
        commandThread_.join();
    }
}

void ServerNetwork::broadcastSnapshot(const SimulationSnapshot& snapshot)
{
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    latestSnapshot_ = snapshot;

    std::vector<std::uint8_t> buffer;
    auto append = [&buffer](const void* data, std::size_t size) {
        const auto* bytes = static_cast<const std::uint8_t*>(data);
        buffer.insert(buffer.end(), bytes, bytes + size);
    };

    append(&snapshot.frame, sizeof(snapshot.frame));

    std::uint32_t playerCount = static_cast<std::uint32_t>(snapshot.players.size());
    append(&playerCount, sizeof(playerCount));
    for (const auto& player : snapshot.players)
    {
        append(&player, sizeof(PlayerState));
    }

    std::uint32_t envCount = static_cast<std::uint32_t>(snapshot.environment.size());
    append(&envCount, sizeof(envCount));
    for (const auto& env : snapshot.environment)
    {
        append(&env, sizeof(EnvironmentState));
    }

    zmq::message_t message(buffer.size());
    if (!buffer.empty())
    {
        std::memcpy(message.data(), buffer.data(), buffer.size());
    }
    snapshotSocket_.send(message, zmq::send_flags::none);
}

bool ServerNetwork::pollCommand(PlayerCommand& outCommand)
{
    return incomingCommands_.pop(outCommand);
}

void ServerNetwork::commandThreadFn()
{
    while (running_)
    {
        zmq::message_t request;
        try
        {
            if (!commandSocket_.recv(request, zmq::recv_flags::none))
            {
                continue;
            }
        }
        catch (const zmq::error_t& e)
        {
            std::cerr << "ZMQ command recv error: " << e.what() << std::endl;
            running_ = false;
            return;
        }

        PlayerCommand command{};
        if (request.size() == sizeof(PlayerCommand))
        {
            std::memcpy(&command, request.data(), sizeof(PlayerCommand));
            incomingCommands_.push(command);
        }

        SimulationSnapshot snapshotCopy;
        {
            std::lock_guard<std::mutex> lock(snapshotMutex_);
            snapshotCopy = latestSnapshot_;
        }

        zmq::message_t reply(sizeof(snapshotCopy.frame));
        std::memcpy(reply.data(), &snapshotCopy.frame, sizeof(snapshotCopy.frame));
        try
        {
            commandSocket_.send(reply, zmq::send_flags::none);
        }
        catch (const zmq::error_t& e)
        {
            std::cerr << "ZMQ command send error: " << e.what() << std::endl;
        }
    }
}

} // namespace net
