#pragma once

#include <cstdint>
#include <string>

#include "entity.h"

struct PlayerCommand
{
    std::uint64_t frame = 0;
    Entity::InputCommand input;
};

struct PlayerState
{
    std::uint64_t frame = 0;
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

