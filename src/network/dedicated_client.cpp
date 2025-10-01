#include "dedicated_client.h"

#include <cstring>
#include <iostream>

namespace net
{

DedicatedClient::DedicatedClient()
    : socket_(context_.context(), zmq::socket_type::req)
{
}

DedicatedClient::~DedicatedClient()
{
    disconnect();
}

bool DedicatedClient::connect(const std::string& endpoint)
{
    disconnect();
    try
    {
        socket_ = zmq::socket_t(context_.context(), zmq::socket_type::req);
        socket_.set(zmq::sockopt::rcvtimeo, 50);
        socket_.set(zmq::sockopt::sndtimeo, 10);
        socket_.set(zmq::sockopt::req_relaxed, 1);
        socket_.set(zmq::sockopt::req_correlate, 1);
        socket_.connect(endpoint);
        endpoint_ = endpoint;
        connected_.store(true);
        return true;
    }
    catch (const zmq::error_t& e)
    {
        std::cerr << "ZMQ dedicated connect error: " << e.what() << std::endl;
        connected_.store(false);
        return false;
    }
}

void DedicatedClient::disconnect()
{
    connected_.store(false);
    try
    {
        if (socket_.handle())
        {
            socket_.close();
        }
    }
    catch (...)
    {
    }
}

std::optional<SimulationSnapshot> DedicatedClient::request(const PlayerCommand& command)
{
    if (!connected_.load())
    {
        return std::nullopt;
    }

    // Send the command
    zmq::message_t req(sizeof(PlayerCommand));
    std::memcpy(req.data(), &command, sizeof(PlayerCommand));
    try
    {
        if (!socket_.send(req, zmq::send_flags::none))
        {
            return std::nullopt;
        }
    }
    catch (const zmq::error_t& e)
    {
        std::cerr << "ZMQ dedicated send error: " << e.what() << std::endl;
        connected_.store(false);
        return std::nullopt;
    }

    // Receive serialized snapshot
    zmq::message_t reply;
    try
    {
        if (!socket_.recv(reply, zmq::recv_flags::none))
        {
            return std::nullopt;
        }
    }
    catch (const zmq::error_t& e)
    {
        std::cerr << "ZMQ dedicated recv error: " << e.what() << std::endl;
        connected_.store(false);
        return std::nullopt;
    }

    const std::uint8_t* data = static_cast<const std::uint8_t*>(reply.data());
    const std::size_t size = reply.size();
    std::size_t offset = 0;

    if (size < sizeof(std::uint64_t))
    {
        return std::nullopt;
    }

    SimulationSnapshot snapshot;
    std::memcpy(&snapshot.frame, data + offset, sizeof(snapshot.frame));
    offset += sizeof(snapshot.frame);

    if (offset + sizeof(std::uint32_t) > size)
    {
        return std::nullopt;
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
            return snapshot; // partial snapshot, return what we have
        }
        std::memcpy(&snapshot.players[i], data + offset, sizeof(PlayerState));
        offset += sizeof(PlayerState);
    }

    if (offset + sizeof(std::uint32_t) > size)
    {
        return snapshot; // no environment section present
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

    return snapshot;
}

} // namespace net

