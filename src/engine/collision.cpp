// Fast AABB collision helpers optimized for SDL3
#include <SDL3/SDL.h>
#include <SDL3/SDL_rect.h>

#include <utility>
#include <vector>

#include "collision.h"

// Move until contact using overlap depth on each axis to avoid overlaps at high speed.

// Move entity towards target while resolving collisions; zeroes velocity on blocked axes
// Optionally returns max penetration along X/Y at the probe position using motion directions
inline bool wouldCollideWithAny(const CollisionSystem& system,
                                Entity* moving, std::vector<Entity>& entities,
                                float newX, float newY,
                                float* outMaxPenX = nullptr, float* outMaxPenY = nullptr,
                                float dirX = 0.0f, float dirY = 0.0f,
                                EventBus* eventBus = nullptr);

// Compact helper to build an SDL_FRect from an Entity (no heap allocations)
static inline SDL_FRect makeRect(const Entity &e) {
    return SDL_FRect{ e.getX(), e.getY(), e.getWidth() * e.getScale(), e.getHeight() * e.getScale() };
}

void CollisionSystem::resolve(Entity& e, std::vector<Entity>& entities,
                              float targetX, float targetY, float targetVx, float targetVy,
                              EventBus* eventBus) const {
    float x = e.getX();
    float y = e.getY();
    const float prevVx = e.getVelocityX();
    const float prevVy = e.getVelocityY();

    // X axis: move to target or to contact using max penetration, clamped to avoid reversing
    float dx = targetX - x;
    const float dirX = (dx > 0.0f) ? 1.0f : (dx < 0.0f ? -1.0f : 0.0f);
    bool collidedX = false;
    if (dirX != 0.0f) {
        float maxPenX = 0.0f;
        collidedX = wouldCollideWithAny(*this, &e, entities, targetX, y, &maxPenX, nullptr, dirX, 0.0f, eventBus);
        if (!collidedX) {
            x = targetX;
        } else {
            const float backoff = SDL_min(SDL_fabsf(dx), maxPenX);
            const float candidate = targetX - dirX * backoff;
            // Clamp to not pass the starting point
            x = (dirX > 0.0f) ? SDL_max(candidate, e.getX()) : SDL_min(candidate, e.getX());
        }
    }

    // Y axis: move to target or to contact similarly, using updated X
    float dy = targetY - y;
    const float dirY = (dy > 0.0f) ? 1.0f : (dy < 0.0f ? -1.0f : 0.0f);
    bool collidedY = false;
    if (dirY != 0.0f) {
        float maxPenY = 0.0f;
        collidedY = wouldCollideWithAny(*this, &e, entities, x, targetY, nullptr, &maxPenY, 0.0f, dirY, eventBus);
        if (!collidedY) {
            y = targetY;
        } else {
            const float backoff = SDL_min(SDL_fabsf(dy), maxPenY);
            const float candidate = targetY - dirY * backoff;
            y = (dirY > 0.0f) ? SDL_max(candidate, e.getY()) : SDL_min(candidate, e.getY());
        }
    }

    // Optional horizontal pushback for controllable entities on collision to avoid sticking
    if (e.isControllable() && collidedX)
    {
        const float push = 6.0f; // small nudge in pixels
        // Push opposite to attempted motion on X; if no motion, push opposite to dirX computed from target delta
        const float pushDir = (targetVx != 0.0f) ? (targetVx > 0.0f ? -1.0f : 1.0f)
                                                 : (dirX > 0.0f ? -1.0f : (dirX < 0.0f ? 1.0f : 0.0f));
        if (pushDir != 0.0f)
        {
            const float nx = x + pushDir * push;
            if (!wouldCollideWithAny(*this, &e, entities, nx, y, nullptr, nullptr, pushDir, 0.0f, eventBus))
            {
                x = nx;
            }
        }
    }

    // Commit. Keep previous velocity on axes that collided; otherwise take target velocity
    e.setX(x);
    e.setY(y);
    if(e.isControllable()) {
        e.setVelocityX(collidedX ? 0 : targetVx);
        e.setVelocityY(collidedY ? 0 : targetVy);
    } else {
        e.setVelocityX(collidedX ? prevVx : targetVx);
        e.setVelocityY(collidedY ? prevVy : targetVy);
    }
}


// Check if moving entity to (newX, newY) would collide with any other entity
inline bool wouldCollideWithAny(const CollisionSystem& system,
                                Entity* moving, std::vector<Entity>& entities,
                                float newX, float newY,
                                float* outMaxPenX, float* outMaxPenY,
                                float dirX, float dirY,
                                EventBus* eventBus) {
    if (!moving) return false;
    Entity next = *moving; // lightweight copy with proposed position
    next.setX(newX);
    next.setY(newY);

    const SDL_FRect pr = makeRect(next);
    bool collided = false;
    float maxPenX = 0.0f;
    float maxPenY = 0.0f;

    for (auto& other : entities) {
        if(other.isDisabled()) continue;
        if (&other == moving) continue;
        auto [xOverlap, yOverlap] = system.overlaps(next, other);
        if (!(xOverlap && yOverlap) || !other.isCollidable()) continue;
        
        const SDL_FRect orc = makeRect(other);

        if(eventBus && moving->isControllable()) {
            if(other.isEnemy()) {
                eventBus->emit(EventBus::EventType::PlayerHitEnemy, *moving, other);
            }
            if(other.isPlatform()) {
                eventBus->emit(EventBus::EventType::PlayerOnPlatform, *moving, other);
            }
        }
        // Always allow local jump reset on platform contact so clients can re-jump in replica mode
        if (moving->isControllable() && other.isPlatform())
        {
            moving->setJumping(false);
        }
        // Only invoke other's update hook when running under authority (eventBus non-null)
        if (eventBus)
        {
            other.getUpdateFunction()(other);
        }

        collided = true;
        if (outMaxPenX && dirX != 0.0f) {
            const float penX = (dirX > 0.0f) ? ((pr.x + pr.w) - orc.x) : ((orc.x + orc.w) - pr.x);
            if (penX > maxPenX) maxPenX = penX;
        }
        if (outMaxPenY && dirY != 0.0f) {
            const float penY = (dirY > 0.0f) ? ((pr.y + pr.h) - orc.y) : ((orc.y + orc.h) - pr.y);
            if (penY > maxPenY) maxPenY = penY;
        }
    }

    if (outMaxPenX) *outMaxPenX = maxPenX;
    if (outMaxPenY) *outMaxPenY = maxPenY;
    
    return collided;
}

std::pair<bool, bool> CollisionSystem::overlaps(const Entity &a, const Entity &b) const {
    const SDL_FRect ra = makeRect(a);
    const SDL_FRect rb = makeRect(b);
    const bool xOverlap = (ra.x < rb.x + rb.w) && (ra.x + ra.w > rb.x);
    const bool yOverlap = (ra.y < rb.y + rb.h) && (ra.y + ra.h > rb.y);
    return {xOverlap, yOverlap};
}
