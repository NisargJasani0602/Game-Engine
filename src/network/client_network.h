#pragma once

#include <atomic>
#include <map>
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
    
    bool discoverAndRegister(const std::string& discoveryEndpoint,
                             const std::string& p2pPublishAddr,
                             std::string& outGameServerCommandAddr,
                             std::string& outGameServerSnapshotAddr,
                             std::map<int, std::string>& outRoster);
    void disconnect();
    bool pollRosterUpdate(std::vector<std::string>& outNewPeers);

    SimulationSnapshot latestSnapshot() const;
    bool sendCommand(const PlayerCommand& command);
    int discoveryId() const { return discoveryId_; }

    PlayerId playerId() const { return playerId_; }
    ZmqContext& context() { return context_; }

private:
    void snapshotThreadFn();
    bool parseRoster(const std::string& rosterStr, std::map<int, std::string>& roster);
    std::vector<std::string> split(const std::string& s, char delimiter);


    ZmqContext context_;
    zmq::socket_t commandSocket_;
    zmq::socket_t snapshotSocket_;

    std::thread snapshotThread_;
    std::atomic<bool> running_;

    mutable std::mutex snapshotMutex_;
    SimulationSnapshot latestSnapshot_;

    int discoveryId_ = -1;
    std::map<int, std::string> roster_;

    std::string commandEndpoint_;
    std::string discoveryEndpoint_;
    std::string snapshotEndpoint_;
    std::atomic<bool> connected_;
    PlayerId playerId_{};
};

}
