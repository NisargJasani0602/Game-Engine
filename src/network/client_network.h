#pragma once

#include <atomic>
#include <string>
#include <mutex>
#include <thread>

#include "zmq_context.h"
#include "../engine/net_types.h"
#include "../engine/snapshot.h"

namespace net
{

class ClientNetwork
{
public:
    ClientNetwork();
    ~ClientNetwork();

    PlayerId connect(const std::string& commandEndpoint, const std::string& snapshotEndpoint);
    void disconnect();

    SimulationSnapshot latestSnapshot() const;
    bool sendCommand(const PlayerCommand& command);

    PlayerId playerId() const { return playerId_; }
    std::string dedicatedEndpoint() const { return dedicatedEndpoint_; }

private:
    void snapshotThreadFn();

    ZmqContext context_;
    zmq::socket_t commandSocket_;
    zmq::socket_t snapshotSocket_;

    std::thread snapshotThread_;
    std::atomic<bool> running_;

    mutable std::mutex snapshotMutex_;
    SimulationSnapshot latestSnapshot_;

    std::string commandEndpoint_;
    std::string snapshotEndpoint_;
    std::string dedicatedEndpoint_;
    std::atomic<bool> connected_;
    PlayerId playerId_{};
};

} // namespace net
