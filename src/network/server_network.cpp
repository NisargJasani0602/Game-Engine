#include "server_network.h"

#include <cstring>
#include <iostream>
#include <mutex>

namespace net
{

ServerNetwork::ServerNetwork()
    : handshakeSocket_(context_.context(), zmq::socket_type::rep)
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
    handshakeSocket_.bind(commandEndpoint);
    handshakeSocket_.set(zmq::sockopt::rcvtimeo, 100);
    snapshotSocket_.bind(snapshotEndpoint);

    handshakeThread_ = std::thread([this]() { handshakeThreadFn(); });
}

void ServerNetwork::stop()
{
    if (!running_)
    {
        return;
    }

    running_ = false;

    if (handshakeSocket_.handle())
    {
        handshakeSocket_.close();
    }
    if (snapshotSocket_.handle())
    {
        snapshotSocket_.close();
    }

    if (handshakeThread_.joinable())
    {
        handshakeThread_.join();
    }
    for (auto& t : clientHandlerThreads_) {
        if (t.joinable())
            t.join();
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

    std::uint32_t removedCount = static_cast<std::uint32_t>(snapshot.disconnectedPlayers.size());
    append(&removedCount, sizeof(removedCount));
    for (const auto& removed : snapshot.disconnectedPlayers)
    {
        append(&removed, sizeof(PlayerId));
    }

    std::uint32_t eventCount = static_cast<std::uint32_t>(snapshot.events.size());
    append(&eventCount, sizeof(eventCount));
    for (const auto& evt : snapshot.events)
    {
        append(&evt, sizeof(events::NetworkEventPacket));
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

void ServerNetwork::handshakeThreadFn()
{
    while (running_)
    {
        zmq::message_t request;
        try
        {
            if (!handshakeSocket_.recv(request, zmq::recv_flags::none))
            {
                continue;
            }
        }
        catch (const zmq::error_t& e)
        {
            if (e.num() != ETERM) {
                std::cerr << "ZMQ handshake recv error: " << e.what() << std::endl;
            }
            return;
        }

        PlayerCommand command{};
        if (request.size() == sizeof(PlayerCommand) &&
            (std::memcpy(&command, request.data(), sizeof(PlayerCommand)), command.type == CommandType::Register))
        {
            command.playerId.value = nextPlayerId_.fetch_add(1);
            incomingCommands_.push(command);

            std::promise<std::string> endpointPromise;
            std::future<std::string> endpointFuture = endpointPromise.get_future();

            clientHandlerThreads_.emplace_back(&ServerNetwork::clientHandlerThreadFn, this, command.playerId, std::move(endpointPromise));

            std::string dedicatedEndpoint = endpointFuture.get();

            std::string reply_str = "ID " + std::to_string(command.playerId.value) + " PORT " + dedicatedEndpoint;
            handshakeSocket_.send(zmq::buffer(reply_str), zmq::send_flags::none);
        }
        else
        {
            std::string error_reply = "ERROR malformed_request";
            handshakeSocket_.send(zmq::buffer(error_reply), zmq::send_flags::none);
        }
    }
}

void ServerNetwork::clientHandlerThreadFn(PlayerId playerId, std::promise<std::string> endpointPromise)
{
    zmq::socket_t socket(context_.context(), zmq::socket_type::rep);

    std::string endpoint = "tcp://*:0";
    socket.bind(endpoint);
    std::string dedicatedEndpoint = socket.get(zmq::sockopt::last_endpoint);
    socket.set(zmq::sockopt::rcvtimeo, 100);
    socket.set(zmq::sockopt::linger, 0);
    
    endpointPromise.set_value(dedicatedEndpoint);

    std::cout << "Server: Client " << playerId.value << " handler thread started on " << dedicatedEndpoint << std::endl;

    zmq::message_t hello_msg;
    if (!socket.recv(hello_msg, zmq::recv_flags::none)) {
        PlayerCommand disconnect{};
        disconnect.type = CommandType::Unregister;
        disconnect.playerId = playerId;
        incomingCommands_.push(disconnect);
        return;
    }
    socket.send(zmq::buffer("OK"), zmq::send_flags::none);

    while (running_) {
        zmq::message_t request;
        try
        {
            if (!socket.recv(request, zmq::recv_flags::none)) {
                if (!running_) {
                    break;
                }
                continue;
            }
        }
        catch (const zmq::error_t& e)
        {
            if (e.num() != ETERM) {
                std::cerr << "ZMQ client " << playerId.value << " handler recv error: " << e.what() << std::endl;
            }
            PlayerCommand disconnect{};
            disconnect.type = CommandType::Unregister;
            disconnect.playerId = playerId;
            incomingCommands_.push(disconnect);
            break;
        }

        PlayerCommand command{};
        bool shouldTerminate = false;
        if (request.size() == sizeof(PlayerCommand)) {
            std::memcpy(&command, request.data(), sizeof(PlayerCommand));
            command.playerId = playerId;
            incomingCommands_.push(command);
            if (command.type == CommandType::Unregister) {
                shouldTerminate = true;
            }
        }

        CommandReply replyPayload{};
        replyPayload.playerId = playerId;
        try
        {
            socket.send(zmq::buffer(&replyPayload, sizeof(replyPayload)), zmq::send_flags::none);
        }
        catch (const zmq::error_t& e)
        {
            if (e.num() != ETERM)
            {
                std::cerr << "ZMQ client " << playerId.value << " handler send error: " << e.what() << std::endl;
            }

            if (command.type != CommandType::Unregister)
            {
                PlayerCommand disconnect{};
                disconnect.type = CommandType::Unregister;
                disconnect.playerId = playerId;
                incomingCommands_.push(disconnect);
            }
            break;
        }

        if (shouldTerminate) {
            break;
        }
    }
}

}
