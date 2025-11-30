#include <SDL3/SDL.h>
#include <SDL3/SDL_rect.h>

#include <utility>
#include <vector>

#include "collision.h"


inline bool wouldCollideWithAny(const CollisionSystem& system,
                                Entity* moving, World& world, std::vector<Entity>& entities,
                                float newX, float newY,
                                float* outMaxPenX = nullptr, float* outMaxPenY = nullptr,
                                float dirX = 0.0f, float dirY = 0.0f,
                                events::EventManager* eventManager = nullptr);

static inline SDL_FRect makeRect(const Entity &e) {
    if (const SDL_FRect* bounds = e.component<SDL_FRect>("bounds")) {
        float scale = e.getScale();
        if (const float* compScale = e.component<float>("scale"))
        {
            scale = *compScale;
        }
        return SDL_FRect{bounds->x, bounds->y, bounds->w * scale, bounds->h * scale};
    }
    float scale = e.getScale();
    if (const float* compScale = e.component<float>("scale"))
    {
        scale = *compScale;
    }
    return SDL_FRect{ e.getX(), e.getY(), e.getWidth() * scale, e.getHeight() * scale };
}

void CollisionSystem::resolve(Entity& e, World& world, std::vector<Entity>& entities,
                              float targetX, float targetY, float targetVx, float targetVy,
                              events::EventManager* eventManager) const {
    float x = e.getX();
    float y = e.getY();
    float prevVx = e.getVelocityX();
    float prevVy = e.getVelocityY();

    if (const SDL_FPoint* velComp = e.component<SDL_FPoint>("velocity"))
    {
        prevVx = velComp->x;
        prevVy = velComp->y;
    }

    float dx = targetX - x;
    const float dirX = (dx > 0.0f) ? 1.0f : (dx < 0.0f ? -1.0f : 0.0f);
    bool collidedX = false;
    if (dirX != 0.0f) {
        float maxPenX = 0.0f;
        collidedX = wouldCollideWithAny(*this, &e, world, entities, targetX, y, &maxPenX, nullptr, dirX, 0.0f, eventManager);
        if (!collidedX) {
            x = targetX;
        } else {
            const float backoff = SDL_min(SDL_fabsf(dx), maxPenX);
            const float candidate = targetX - dirX * backoff;
            x = (dirX > 0.0f) ? SDL_max(candidate, e.getX()) : SDL_min(candidate, e.getX());
        }
    }

    float dy = targetY - y;
    const float dirY = (dy > 0.0f) ? 1.0f : (dy < 0.0f ? -1.0f : 0.0f);
    bool collidedY = false;
    if (dirY != 0.0f) {
        float maxPenY = 0.0f;
        collidedY = wouldCollideWithAny(*this, &e, world, entities, x, targetY, nullptr, &maxPenY, 0.0f, dirY, eventManager);
        if (!collidedY) {
            y = targetY;
        } else {
            const float backoff = SDL_min(SDL_fabsf(dy), maxPenY);
            const float candidate = targetY - dirY * backoff;
            y = (dirY > 0.0f) ? SDL_max(candidate, e.getY()) : SDL_min(candidate, e.getY());
        }
    }

    if (e.isControllable() && collidedX)
    {
        const float push = 6.0f;
        const float pushDir = (targetVx != 0.0f) ? (targetVx > 0.0f ? -1.0f : 1.0f)
                                                 : (dirX > 0.0f ? -1.0f : (dirX < 0.0f ? 1.0f : 0.0f));
        if (pushDir != 0.0f)
        {
            const float nx = x + pushDir * push;
            if (!wouldCollideWithAny(*this, &e, world, entities, nx, y, nullptr, nullptr, pushDir, 0.0f, eventManager))
            {
                x = nx;
            }
        }
    }

    e.setX(x);
    e.setY(y);
    if(e.isControllable()) {
        e.setVelocityX(collidedX ? 0 : targetVx);
        e.setVelocityY(collidedY ? 0 : targetVy);
    } else {
        if (e.hasComponent("arkanoid_ball"))
        {
            float vx = e.getVelocityX();
            float vy = e.getVelocityY();

            if (!collidedX)
            {
                vx = targetVx;
            }
            if (!collidedY)
            {
                vy = targetVy;
            }

            e.setVelocityX(vx);
            e.setVelocityY(vy);
        }
        else
        {
            e.setVelocityX(collidedX ? prevVx : targetVx);
            e.setVelocityY(collidedY ? prevVy : targetVy);
        }
    }
}


inline bool wouldCollideWithAny(const CollisionSystem& system,
                                Entity* moving, World& world, std::vector<Entity>& entities,
                                float newX, float newY,
                                float* outMaxPenX, float* outMaxPenY,
                                float dirX, float dirY,
                                events::EventManager* eventManager) {
    if (!moving) return false;
    Entity next = *moving;
    next.setX(newX);
    next.setY(newY);

    const SDL_FRect pr = makeRect(next);
    const bool movingCollidable = moving->isCollidable();
    const bool isArkanoidBall = moving->hasComponent("arkanoid_ball");
    bool collided = false;
    float maxPenX = 0.0f;
    float maxPenY = 0.0f;

    auto queueCollisionEvent = [&](Entity& mover, Entity& collider, bool isCheckpoint) {
        if (!eventManager || !mover.isControllable())
        {
            return;
        }

        const World::EntityId moverId = world.idForEntity(&mover);
        const World::EntityId otherId = world.idForEntity(&collider);
        if (moverId == World::InvalidId || otherId == World::InvalidId)
        {
            return;
        }

        events::CollisionEvent evt;
        evt.subjectId = moverId;
        evt.otherId = otherId;
        evt.otherIsEnemy = collider.isEnemy();
        evt.otherIsPlatform = collider.isPlatform();
        evt.triggeredCheckpoint = isCheckpoint;
        eventManager->queue(std::move(evt), events::EventPriority::High);
    };

    for (auto& other : entities) {
        if(other.isDisabled()) continue;
        if (&other == moving) continue;
        auto [xOverlap, yOverlap] = system.overlaps(next, other);
        if (!(xOverlap && yOverlap)) continue;

        const bool* checkpointFlag = other.component<bool>("checkpoint");
        const bool isCheckpoint = checkpointFlag && *checkpointFlag;

        if (eventManager && moving->isControllable() &&
            (isCheckpoint || other.isEnemy() || other.isPlatform()))
        {
            queueCollisionEvent(*moving, other, isCheckpoint);
        }

        const bool otherCollidable = other.isCollidable();

        if (!movingCollidable || !otherCollidable) {
            continue;
        }


        const SDL_FRect orc = makeRect(other);

        if (eventManager)
        {
            other.getUpdateFunction()(other);
        }

        if (isArkanoidBall)
        {
            if (other.hasComponent("arkanoid_brick"))
            {
                other.isCollidable(false);
                other.setDisabled(true);
            }

            const float defaultSpeed = 220.0f;

            if (dirX != 0.0f)
            {
                float vx = moving->getVelocityX();
                if (vx == 0.0f)
                {
                    vx = (dirX > 0.0f) ? defaultSpeed : -defaultSpeed;
                }
                moving->setVelocityX(-vx);
            }

            if (dirY != 0.0f)
            {
                float vy = moving->getVelocityY();
                if (vy == 0.0f)
                {
                    vy = (dirY > 0.0f) ? defaultSpeed : -defaultSpeed;
                }
                moving->setVelocityY(-vy);
            }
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
