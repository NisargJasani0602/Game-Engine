#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "net_types.h"

struct SimulationSnapshot
{
    std::uint64_t frame = 0;
    std::vector<PlayerState> players;
    std::vector<EnvironmentState> environment;
};

// Simple inline helpers to keep networking code DRY
inline std::vector<std::uint8_t> serializeSnapshot(const SimulationSnapshot& snapshot)
{
    std::vector<std::uint8_t> buffer;
    buffer.reserve(sizeof(snapshot.frame) + sizeof(std::uint32_t) * 2 + snapshot.players.size() * sizeof(PlayerState) + snapshot.environment.size() * sizeof(EnvironmentState));

    auto append = [&buffer](const void* data, std::size_t size)
    {
        const auto* bytes = static_cast<const std::uint8_t*>(data);
        buffer.insert(buffer.end(), bytes, bytes + size);
    };

    append(&snapshot.frame, sizeof(snapshot.frame));

    std::uint32_t playerCount = static_cast<std::uint32_t>(snapshot.players.size());
    append(&playerCount, sizeof(playerCount));
    for (const auto& player : snapshot.players)
    {
        append(&player, sizeof(PlayerState));
    }

    std::uint32_t envCount = static_cast<std::uint32_t>(snapshot.environment.size());
    append(&envCount, sizeof(envCount));
    for (const auto& env : snapshot.environment)
    {
        append(&env, sizeof(EnvironmentState));
    }

    return buffer;
}

inline bool deserializeSnapshot(const std::uint8_t* data, std::size_t size, SimulationSnapshot& out)
{
    if (!data || size < sizeof(std::uint64_t))
    {
        return false;
    }

    std::size_t offset = 0;
    std::memcpy(&out.frame, data + offset, sizeof(out.frame));
    offset += sizeof(out.frame);

    if (offset + sizeof(std::uint32_t) > size)
    {
        return false;
    }
    std::uint32_t playerCount = 0;
    std::memcpy(&playerCount, data + offset, sizeof(playerCount));
    offset += sizeof(playerCount);

    out.players.resize(playerCount);
    for (std::uint32_t i = 0; i < playerCount; ++i)
    {
        if (offset + sizeof(PlayerState) > size)
        {
            out.players.resize(i);
            return true; // partial is acceptable
        }
        std::memcpy(&out.players[i], data + offset, sizeof(PlayerState));
        offset += sizeof(PlayerState);
    }

    if (offset + sizeof(std::uint32_t) > size)
    {
        out.environment.clear();
        return true;
    }
    std::uint32_t envCount = 0;
    std::memcpy(&envCount, data + offset, sizeof(envCount));
    offset += sizeof(envCount);

    out.environment.resize(envCount);
    for (std::uint32_t i = 0; i < envCount; ++i)
    {
        if (offset + sizeof(EnvironmentState) > size)
        {
            out.environment.resize(i);
            break;
        }
        std::memcpy(&out.environment[i], data + offset, sizeof(EnvironmentState));
        offset += sizeof(EnvironmentState);
    }
    return true;
}
