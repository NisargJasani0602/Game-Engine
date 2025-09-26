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

    zmq::message_t message(sizeof(snapshot.frame));
    std::memcpy(message.data(), &snapshot.frame, sizeof(snapshot.frame));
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
        if (!commandSocket_.recv(request, zmq::recv_flags::none))
        {
            continue;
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
        commandSocket_.send(reply, zmq::send_flags::none);
    }
}

} // namespace net
