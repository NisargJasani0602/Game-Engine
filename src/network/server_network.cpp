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
    handshakeSocket_.set(zmq::sockopt::rcvtimeo, 100); // Longer timeout for handshake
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
            // This is a new client joining. Assign an ID.
            command.playerId.value = nextPlayerId_.fetch_add(1);
            incomingCommands_.push(command);

            // Prepare to receive the new endpoint from the handler thread
            std::promise<std::string> endpointPromise;
            std::future<std::string> endpointFuture = endpointPromise.get_future();

            // Create a dedicated handler thread for this client
            clientHandlerThreads_.emplace_back(&ServerNetwork::clientHandlerThreadFn, this, command.playerId, std::move(endpointPromise));

            // Wait for the handler thread to bind and report its endpoint
            std::string dedicatedEndpoint = endpointFuture.get();

            // Reply to the client with its ID and the new dedicated endpoint
            std::string reply_str = "ID " + std::to_string(command.playerId.value) + " PORT " + dedicatedEndpoint;
            handshakeSocket_.send(zmq::buffer(reply_str), zmq::send_flags::none);
        }
        else
        {
            // Malformed request or not a register command
            std::string error_reply = "ERROR malformed_request";
            handshakeSocket_.send(zmq::buffer(error_reply), zmq::send_flags::none);
        }
    }
}

void ServerNetwork::clientHandlerThreadFn(PlayerId playerId, std::promise<std::string> endpointPromise)
{
    // Each thread gets its own socket, owned by this function's stack.
    zmq::socket_t socket(context_.context(), zmq::socket_type::rep);

    // Bind to an ephemeral port
    std::string endpoint = "tcp://*:0";
    socket.bind(endpoint);
    std::string dedicatedEndpoint = socket.get(zmq::sockopt::last_endpoint);
    
    // Fulfill the promise to unblock the handshake thread
    endpointPromise.set_value(dedicatedEndpoint);

    std::cout << "Server: Client " << playerId.value << " handler thread started on " << dedicatedEndpoint << std::endl;

    // Wait for the client's "hello" message on this new socket to confirm the connection
    zmq::message_t hello_msg;
    if (!socket.recv(hello_msg, zmq::recv_flags::none)) {
        return; // Client failed to connect
    }
    socket.send(zmq::buffer("OK"), zmq::send_flags::none); // Acknowledge the "hello"

    // Now, enter the main command loop for this client
    while (running_) {
        zmq::message_t request;
        try
        {
            if (!socket.recv(request, zmq::recv_flags::none)) {
                continue;
            }
        }
        catch (const zmq::error_t& e)
        {
            if (e.num() != ETERM) {
                std::cerr << "ZMQ client " << playerId.value << " handler recv error: " << e.what() << std::endl;
            }
            return;
        }

        PlayerCommand command{};
        if (request.size() == sizeof(PlayerCommand)) {
            std::memcpy(&command, request.data(), sizeof(PlayerCommand));
            command.playerId = playerId; // Enforce the player ID for this thread
            incomingCommands_.push(command);
        }

        // Acknowledge the command
        CommandReply replyPayload{};
        replyPayload.playerId = playerId;
        socket.send(zmq::buffer(&replyPayload, sizeof(replyPayload)), zmq::send_flags::none);
    }
}

} // namespace net
