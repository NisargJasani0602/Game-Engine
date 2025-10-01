#pragma once

#include <mutex>
#include <thread>
#include <atomic>
#include <unordered_map>
#include <vector>
#include <memory>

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
    void setDedicatedEndpoint(PlayerId playerId, const std::string& endpoint);

    std::string dedicatedEndpointFor(PlayerId playerId) const;
    bool popDedicatedReply(PlayerId playerId, std::vector<std::uint8_t>& payload);
    void pushDedicatedReply(PlayerId playerId, const std::vector<std::uint8_t>& payload);
    void queueSnapshotForPlayer(PlayerId playerId, const SimulationSnapshot& snapshot);

    void ensureDedicatedEndpoint(PlayerId playerId);
    std::unique_ptr<zmq::socket_t> takeDedicatedSocket(PlayerId playerId);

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
    mutable std::mutex dedicatedMutex_;
    std::unordered_map<std::uint32_t, std::string> dedicatedEndpoints_;
    std::unordered_map<std::uint32_t, std::vector<std::vector<std::uint8_t>>> dedicatedQueue_;
    std::unordered_map<std::uint32_t, zmq::socket_t> dedicatedSockets_;
    std::string commandEndpoint_;
    std::uint16_t nextDedicatedPort_ = 6001;
};

} // namespace net
