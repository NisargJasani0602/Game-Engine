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

    bool start(const std::string& publishBindEndpoint, const std::vector<std::string>& peerSubscribeEndpoints);
    void stop();

    bool publish(const PlayerState& state);

    void addPeer(const std::string& endpoint);

    std::string getPublishEndpoint() const;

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

}
