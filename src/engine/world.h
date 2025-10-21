#pragma once

#include <cstddef>
#include <vector>

#include "entity.h"

class World
{
public:
    using EntityId = std::size_t;
    using EntityContainer = std::vector<Entity>;

    static constexpr EntityId InvalidId = static_cast<EntityId>(-1);

    EntityId addEntity(const Entity& entity);
    Entity* getEntity(EntityId id);
    const Entity* getEntity(EntityId id) const;
    EntityId idForEntity(const Entity* entity) const;
    EntityContainer& entities();
    const EntityContainer& entities() const;
    bool removeEntity(EntityId id);
    void clear();

private:
    EntityContainer entities_;
    std::vector<EntityId> idToIndex_;
    std::vector<EntityId> indexToId_;
    EntityId nextId_ = 0;
};
