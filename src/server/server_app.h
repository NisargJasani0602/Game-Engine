#pragma once

#include <atomic>
#include <mutex>

#include "../engine/simulation.h"
#include "../engine/time/timeline.h"
#include "../engine/net_types.h"
#include "../engine/snapshot.h"
#include "../network/server_network.h"

namespace server
{

class ServerApp
{
public:
    ServerApp();

    void start();
    void stop();

    void enqueueCommand(const PlayerCommand& command);
    void tick();

    Simulation& simulation();

    // Control whether snapshots broadcast include player states
    void setBroadcastPlayers(bool enabled) { broadcastPlayers_ = enabled; }

private:
    Simulation simulation_;
    std::atomic<bool> running_;
    std::uint64_t frame_;

    loopy::time::Timeline realTimeline_;
    loopy::time::Timeline gameTimeline_;
    double accumulator_;
    double fixedStep_;
    net::ServerNetwork network_;

    bool broadcastPlayers_ = true;
};

} // namespace server
