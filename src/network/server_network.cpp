#include "server_network.h"

#include <cstring>
#include <cstdio>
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
    commandEndpoint_ = commandEndpoint;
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

namespace
{
std::vector<std::uint8_t> serializeSnapshot(const SimulationSnapshot& snapshot)
{
    std::vector<std::uint8_t> buffer;
    buffer.reserve(sizeof(snapshot.frame) + sizeof(std::uint32_t) * 2 + snapshot.players.size() * sizeof(PlayerState) + snapshot.environment.size() * sizeof(EnvironmentState));

    auto append = [&buffer](const void* data, std::size_t size)
    {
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

    return buffer;
}
}

void ServerNetwork::broadcastSnapshot(const SimulationSnapshot& snapshot)
{
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    latestSnapshot_ = snapshot;

    auto buffer = serializeSnapshot(snapshot);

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

void ServerNetwork::setDedicatedEndpoint(PlayerId playerId, const std::string& endpoint)
{
    std::lock_guard<std::mutex> lock(dedicatedMutex_);
    dedicatedEndpoints_[playerId.value] = endpoint;
}

std::string ServerNetwork::dedicatedEndpointFor(PlayerId playerId) const
{
    std::lock_guard<std::mutex> lock(dedicatedMutex_);
    auto it = dedicatedEndpoints_.find(playerId.value);
    if (it != dedicatedEndpoints_.end())
    {
        return it->second;
    }
    return {};
}

void ServerNetwork::pushDedicatedReply(PlayerId playerId, const std::vector<std::uint8_t>& payload)
{
    std::lock_guard<std::mutex> lock(dedicatedMutex_);
    dedicatedQueue_[playerId.value].push_back(payload);
}

bool ServerNetwork::popDedicatedReply(PlayerId playerId, std::vector<std::uint8_t>& payload)
{
    std::lock_guard<std::mutex> lock(dedicatedMutex_);
    auto it = dedicatedQueue_.find(playerId.value);
    if (it == dedicatedQueue_.end() || it->second.empty())
    {
        return false;
    }
    payload = std::move(it->second.front());
    it->second.erase(it->second.begin());
    return true;
}

void ServerNetwork::ensureDedicatedEndpoint(PlayerId playerId)
{
    std::lock_guard<std::mutex> lock(dedicatedMutex_);
    if (dedicatedEndpoints_.count(playerId.value) != 0)
    {
        return;
    }

    std::uint16_t port = nextDedicatedPort_++;
    if (nextDedicatedPort_ == 0)
    {
        nextDedicatedPort_ = port + 1;
    }

    std::string bindEndpoint = "tcp://*:" + std::to_string(port);
    char hostBuf[128] = {0};
    if (!commandEndpoint_.empty())
    {
        // reuse host from command endpoint (tcp://host:port)
        auto pos = commandEndpoint_.find("tcp://");
        if (pos != std::string::npos)
        {
            auto hostStart = pos + 6;
            auto colon = commandEndpoint_.find(':', hostStart);
            if (colon != std::string::npos)
            {
                std::string host = commandEndpoint_.substr(hostStart, colon - hostStart);
                if (host.empty() || host == "*" || host == "0.0.0.0")
                {
                    host = "127.0.0.1";
                }
                if (!host.empty())
                {
                    std::snprintf(hostBuf, sizeof(hostBuf), "tcp://%s:%u", host.c_str(), port);
                }
            }
        }
    }
    std::string advertiseEndpoint = hostBuf[0] ? hostBuf : ("tcp://127.0.0.1:" + std::to_string(port));
    zmq::socket_t rep(context_.context(), zmq::socket_type::rep);
    rep.bind(bindEndpoint);
    dedicatedSockets_.emplace(playerId.value, std::move(rep));
    dedicatedEndpoints_[playerId.value] = advertiseEndpoint;
}

std::unique_ptr<zmq::socket_t> ServerNetwork::takeDedicatedSocket(PlayerId playerId)
{
    std::lock_guard<std::mutex> lock(dedicatedMutex_);
    auto it = dedicatedSockets_.find(playerId.value);
    if (it == dedicatedSockets_.end())
    {
        return nullptr;
    }
    auto up = std::make_unique<zmq::socket_t>(std::move(it->second));
    dedicatedSockets_.erase(it);
    return up;
}

void ServerNetwork::queueSnapshotForPlayer(PlayerId playerId, const SimulationSnapshot& snapshot)
{
    auto serialized = serializeSnapshot(snapshot);
    pushDedicatedReply(playerId, serialized);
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
            if (command.type == CommandType::Register)
            {
                if (command.playerId.value == 0)
                {
                    command.playerId.value = nextPlayerId_.fetch_add(1);
                }
                ensureDedicatedEndpoint(command.playerId);
            }
            incomingCommands_.push(command);
        }

        SimulationSnapshot snapshotCopy;
        {
            std::lock_guard<std::mutex> lock(snapshotMutex_);
            snapshotCopy = latestSnapshot_;
        }

        CommandReply replyPayload{};
        replyPayload.acknowledgedFrame = snapshotCopy.frame;
        replyPayload.playerId = command.playerId;
        {
            std::lock_guard<std::mutex> lock(dedicatedMutex_);
            auto it = dedicatedEndpoints_.find(command.playerId.value);
            if (it != dedicatedEndpoints_.end())
            {
                std::snprintf(replyPayload.dedicatedEndpoint,
                             sizeof(replyPayload.dedicatedEndpoint),
                             "%s", it->second.c_str());
            }
        }

        zmq::message_t reply(sizeof(CommandReply));
        std::memcpy(reply.data(), &replyPayload, sizeof(CommandReply));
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
