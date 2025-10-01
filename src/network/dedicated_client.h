#pragma once

#include <atomic>
#include <optional>
#include <string>

#include "zmq_context.h"
#include "../engine/net_types.h"
#include "../engine/snapshot.h"

namespace net
{

// Minimal dedicated client for per-player request/reply snapshots
class DedicatedClient
{
public:
    DedicatedClient();
    ~DedicatedClient();

    bool connect(const std::string& endpoint);
    void disconnect();

    // Sends a PlayerCommand and waits for a serialized SimulationSnapshot
    std::optional<SimulationSnapshot> request(const PlayerCommand& command);

private:
    ZmqContext context_;
    zmq::socket_t socket_;
    std::atomic<bool> connected_{false};
    std::string endpoint_;
};

} // namespace net

