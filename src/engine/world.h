#pragma once

#include <vector>

#include "entity.h"

class World
{
public:
    using EntityContainer = std::vector<Entity>;

    Entity* addEntity(const Entity& entity);
    EntityContainer& entities();
    const EntityContainer& entities() const;
    void clear();

private:
    EntityContainer entities_;
};

