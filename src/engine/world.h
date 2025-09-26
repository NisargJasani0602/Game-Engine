#pragma once

#include <cstddef>
#include <vector>

#include "entity.h"

class World
{
public:
    using EntityId = std::size_t;
    using EntityContainer = std::vector<Entity>;

    EntityId addEntity(const Entity& entity);
    Entity* getEntity(EntityId id);
    const Entity* getEntity(EntityId id) const;
    EntityContainer& entities();
    const EntityContainer& entities() const;
    void clear();

private:
    EntityContainer entities_;
    std::vector<EntityId> idToIndex_;
    EntityId nextId_ = 0;
};
