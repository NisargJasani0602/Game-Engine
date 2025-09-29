#include "peer_network.h"

#include <cstring>
#include <iostream>

namespace net
{

PeerNetwork::PeerNetwork()
    : pub_(context_.context(), zmq::socket_type::pub)
    , sub_(context_.context(), zmq::socket_type::sub)
{
}

PeerNetwork::~PeerNetwork()
{
    stop();
}

bool PeerNetwork::start(const std::string& publishBindEndpoint, const std::vector<std::string>& peerSubscribeEndpoints)
{
    try
    {
        pub_.bind(publishBindEndpoint);
        sub_.set(zmq::sockopt::subscribe, "");
        sub_.set(zmq::sockopt::rcvtimeo, 10);
        for (const auto& ep : peerSubscribeEndpoints)
        {
            if (!ep.empty())
            {
                sub_.connect(ep);
            }
        }
    }
    catch (const zmq::error_t& e)
    {
        std::cerr << "PeerNetwork start error: " << e.what() << std::endl;
        return false;
    }

    running_ = true;
    recvThread_ = std::thread([this]() { recvThreadFn(); });
    return true;
}

void PeerNetwork::stop()
{
    running_ = false;

    if (sub_.handle())
    {
        try { sub_.close(); } catch (...) {}
    }
    if (pub_.handle())
    {
        try { pub_.close(); } catch (...) {}
    }
    if (recvThread_.joinable())
    {
        recvThread_.join();
    }
}

bool PeerNetwork::publish(const PlayerState& state)
{
    zmq::message_t msg(sizeof(PlayerState));
    std::memcpy(msg.data(), &state, sizeof(PlayerState));
    try
    {
        auto sent = pub_.send(msg, zmq::send_flags::dontwait);
        return static_cast<bool>(sent);
    }
    catch (const zmq::error_t& e)
    {
        std::cerr << "PeerNetwork publish error: " << e.what() << std::endl;
        return false;
    }
}

bool PeerNetwork::poll(PlayerState& out)
{
    std::lock_guard<std::mutex> lock(queueMutex_);
    if (queue_.empty()) return false;
    out = queue_.front();
    queue_.pop();
    return true;
}

void PeerNetwork::recvThreadFn()
{
    while (running_)
    {
        zmq::message_t msg;
        try
        {
            if (!sub_.recv(msg, zmq::recv_flags::none))
            {
                continue;
            }
        }
        catch (const zmq::error_t& e)
        {
            // Socket likely closed; exit thread
            return;
        }

        if (msg.size() != sizeof(PlayerState))
        {
            continue;
        }

        PlayerState ps{};
        std::memcpy(&ps, msg.data(), sizeof(PlayerState));
        {
            std::lock_guard<std::mutex> lock(queueMutex_);
            queue_.push(ps);
        }
    }
}

} // namespace net

