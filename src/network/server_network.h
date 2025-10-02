#pragma once

#include <atomic>
#include <mutex>
#include <thread>
#include <future>
#include <vector>
#include <string>

#include "zmq_context.h"
#include "../engine/net_types.h"
#include "../engine/snapshot.h"
#include "../engine/command_queue.h"

namespace net
{

class ServerNetwork
{
public:
    ServerNetwork();
    ~ServerNetwork();

    void start(const std::string& commandEndpoint, const std::string& snapshotEndpoint);
    void stop();

    void broadcastSnapshot(const SimulationSnapshot& snapshot);
    void setP2PMode(bool enabled) { p2pMode_ = enabled; }
    bool pollCommand(PlayerCommand& outCommand);

private:
    void handshakeThreadFn();
    void clientHandlerThreadFn(PlayerId playerId, std::promise<std::string> endpointPromise);

    ZmqContext context_;
    zmq::socket_t handshakeSocket_;
    zmq::socket_t snapshotSocket_;

    std::thread handshakeThread_;
    std::vector<std::thread> clientHandlerThreads_;
    std::atomic<bool> running_;
    std::atomic<bool> p2pMode_{false};
    std::atomic<std::uint32_t> nextPlayerId_{1};

    CommandQueue incomingCommands_;
    std::mutex snapshotMutex_;
    SimulationSnapshot latestSnapshot_;
};

}
