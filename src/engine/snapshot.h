#pragma once

#include <vector>

#include "net_types.h"
#include "events.h"

struct SimulationSnapshot
{
    std::uint64_t frame = 0;
    std::vector<PlayerState> players;
    std::vector<EnvironmentState> environment;
    std::vector<PlayerId> disconnectedPlayers;
    std::vector<events::NetworkEventPacket> events;
};
