#pragma once

#include <cstdint>
#include <cstdint>
#include <string>

#include "entity.h"

enum class CommandType : std::uint32_t
{
    Register = 0,
    Input = 1,
    PreferP2P = 2 // Client indicates hybrid P2P; server should not broadcast player states
};

struct PlayerId
{
    std::uint32_t value = 0;
};

struct PlayerCommand
{
    CommandType type = CommandType::Input;
    std::uint64_t frame = 0;
    PlayerId playerId{};
    Entity::InputCommand input;
    // Client-authoritative state for controllable entities
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    bool jumping = false;
};

struct CommandReply
{
    std::uint64_t acknowledgedFrame = 0;
    PlayerId playerId{};
    float spawnX = 0.0f;
    float spawnY = 0.0f;
    char dedicatedEndpoint[128] = {0};
};

struct PlayerState
{
    std::uint64_t frame = 0;
    PlayerId playerId{};
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    bool jumping = false;
};

struct EnvironmentState
{
    std::uint64_t frame = 0;
    std::uint32_t entityId = 0;
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
};
