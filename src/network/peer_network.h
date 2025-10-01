#pragma once

#include <atomic>
#include <mutex>
#include <queue>
#include <string>
#include <vector>
#include <thread>

#include "zmq_context.h"
#include "../engine/net_types.h"

namespace net
{

class PeerNetwork
{
public:
    PeerNetwork();
    ~PeerNetwork();

    // Bind a PUB endpoint for our PlayerState and connect SUB to peers
    bool start(const std::string& publishBindEndpoint, const std::vector<std::string>& peerSubscribeEndpoints);
    void stop();

    // Publish our current PlayerState to peers
    bool publish(const PlayerState& state);

    // Connect to a new peer after start() has been called
    void addPeer(const std::string& endpoint);

    // Get the actual endpoint the PUB socket is bound to
    std::string getPublishEndpoint() const;

    // Non-blocking pop of the next received PlayerState (from any peer)
    bool poll(PlayerState& out);

private:
    void recvThreadFn();

    ZmqContext context_;
    zmq::socket_t pub_;
    zmq::socket_t sub_;

    std::atomic<bool> running_{false};
    std::thread recvThread_;

    std::mutex queueMutex_;
    std::queue<PlayerState> queue_;
};

} // namespace net
