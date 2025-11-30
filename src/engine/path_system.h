#pragma once

#include <vector>

#include "entity.h"

class PathSystem
{
public:
    void update(std::vector<Entity>& entities, bool replicaMode) const;
};
