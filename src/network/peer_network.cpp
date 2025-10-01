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
        sub_.set(zmq::sockopt::rcvtimeo, 100); // Use a slightly longer timeout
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

    // The thread must be joined before the sockets it uses are closed.
    if (recvThread_.joinable())
    {
        recvThread_.join();
    }

    if (sub_.handle())
    {
        try { sub_.close(); } catch (...) {}
    }
    if (pub_.handle())
    {
        try { pub_.close(); } catch (...) {}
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

void PeerNetwork::addPeer(const std::string& endpoint)
{
    if (!endpoint.empty())
    {
        try {
            std::cout << "[P2P] Connecting to new peer: " << endpoint << std::endl;
            sub_.connect(endpoint);
        } catch (const zmq::error_t& e) {
            std::cerr << "PeerNetwork addPeer error: " << e.what() << std::endl;
        }
    }
}

std::string PeerNetwork::getPublishEndpoint() const
{
    return pub_.get(zmq::sockopt::last_endpoint);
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
