#pragma once

#include <cstdint>
#include <cstdint>
#include <string>

#include "entity.h"

enum class CommandType : std::uint32_t
{
    Register = 0,
    Input = 1,
    PreferP2P = 2,
    Unregister = 3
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
    float scale = 1.0f;
    bool attackActive = false;
    float attackTimer = 0.0f;
    bool moveIntent = false;
};

struct EnvironmentState
{
    std::uint64_t frame = 0;
    std::uint32_t entityId = 0;
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    bool disabled = false;
    float scale = 1.0f;
    std::uint32_t enemyHitCount = 0;
    bool enemyHitActive = false;
    float enemyHitTimer = 0.0f;
    bool enemyDieActive = false;
    float enemyDieTimer = 0.0f;
    float enemyDieDuration = 0.0f;
    std::uint32_t enemyDieFrame = 0;
};
