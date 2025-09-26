#pragma once

#include <cstdint>
#include <vector>

#include "entity.h"

class AnimationSystem
{
public:
    void update(std::vector<Entity>& entities, std::uint64_t frame) const;
};

