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

    SimulationSnapshot snapshot;
    if (!deserializeSnapshot(static_cast<const std::uint8_t*>(reply.data()), reply.size(), snapshot))
    {
        return std::nullopt;
    }
    return snapshot;
}

} // namespace net
