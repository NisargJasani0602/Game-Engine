// Simple collision helpers for Entities (AABB)
#ifndef COLLISION_H
#define COLLISION_H

#include <SDL3/SDL.h>
#include <utility>
#include <vector>

#include "entity.h"
#include "event_bus.h"

class CollisionSystem
{
public:
    std::pair<bool, bool> overlaps(const Entity& a, const Entity& b) const;

    void resolve(Entity& entity, std::vector<Entity>& entities,
                 float targetX, float targetY, float targetVx, float targetVy,
                 EventBus* eventBus) const;
};

#endif // COLLISION_H
