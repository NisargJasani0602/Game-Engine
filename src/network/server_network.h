#pragma once

#include <mutex>
#include <thread>
#include <atomic>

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
    bool pollCommand(PlayerCommand& outCommand);

private:
    void commandThreadFn();

    ZmqContext context_;
    zmq::socket_t commandSocket_;
    zmq::socket_t snapshotSocket_;

    std::thread commandThread_;
    std::atomic<bool> running_;
    std::atomic<std::uint32_t> nextPlayerId_{1};

    CommandQueue incomingCommands_;
    std::mutex snapshotMutex_;
    SimulationSnapshot latestSnapshot_;
};

} // namespace net
