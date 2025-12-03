#include "ArkanoidBallPool.h"

#include <SDL3/SDL.h>

ArkanoidBallPool::ArkanoidBallPool(int slotSize, int numSlots)
    : alloc(
          (slotSize < static_cast<int>(sizeof(ArkanoidBall)))
              ? static_cast<int>(sizeof(ArkanoidBall))
              : slotSize,
          (numSlots > 0) ? numSlots : 0)
    , activeIDs(nullptr)
    , activeCount(0)
    , capacity((numSlots > 0) ? numSlots : 0)
{
    if (capacity > 0) {
        activeIDs = new int[capacity];
        for (int i = 0; i < capacity; ++i) {
            activeIDs[i] = -1;
        }
    }
}

ArkanoidBallPool::~ArkanoidBallPool()
{
    // Explicitly destroy any remaining active balls
    for (int i = 0; i < activeCount; ++i) {
        int id = activeIDs[i];
        ArkanoidBall* ball = reinterpret_cast<ArkanoidBall*>(alloc.getPtr(id));
        if (ball) {
            alloc.destroy(id, ball);
        }
    }
    delete[] activeIDs;
}

ArkanoidBall* ArkanoidBallPool::spawn(float x, float y, float vx, float vy)
{
    if (activeCount >= capacity || capacity <= 0) {
        SDL_Log("ArkanoidBallPool FULL! Cannot spawn more balls.");
        return nullptr;
    }

    int id = -1;
    ArkanoidBall* ball = alloc.construct<ArkanoidBall>(id, x, y, vx, vy);
    if (!ball) {
        SDL_Log("ArkanoidBallPool allocator could not construct ArkanoidBall (pool full or slot too small).");
        return nullptr;
    }

    activeIDs[activeCount++] = id;
    return ball;
}

namespace {
bool overlaps(const ArkanoidBall& ball, const Entity& e, float radius)
{
    const float scale = e.component<float>("scale") ? *e.component<float>("scale") : e.getScale();
    const float ex = e.getX();
    const float ey = e.getY();
    float ew = e.getWidth() * scale;
    float eh = e.getHeight() * scale;
    if (const SDL_FRect* bounds = e.component<SDL_FRect>("bounds")) {
        ew = bounds->w * scale;
        eh = bounds->h * scale;
    }

    const float bx0 = ball.x - radius;
    const float by0 = ball.y - radius;
    const float bx1 = ball.x + radius;
    const float by1 = ball.y + radius;

    const float ex1 = ex + ew;
    const float ey1 = ey + eh;

    return (bx0 < ex1 && bx1 > ex && by0 < ey1 && by1 > ey);
}
}

void ArkanoidBallPool::update(float dt, float screenW, float screenH, const std::vector<Entity>& colliders)
{
    for (int i = 0; i < activeCount; ) {
        int id = activeIDs[i];
        ArkanoidBall* ball = reinterpret_cast<ArkanoidBall*>(alloc.getPtr(id));

        if (!ball) {
            activeIDs[i] = activeIDs[activeCount - 1];
            --activeCount;
            continue;
        }

        const bool wasLastBall = (activeCount == 1);

        ball->update(dt, screenW, screenH);

        // Simple collision against bricks/paddle entities
        for (const auto& e : colliders)
        {
            if (!e.isCollidable() || e.isDisabled())
            {
                continue;
            }

            const bool isBrick = e.hasComponent("arkanoid_brick");
            const bool isPaddle = e.getName() == std::string("ArkanoidPaddle");
            if (!isBrick && !isPaddle)
            {
                continue;
            }

            if (!overlaps(*ball, e, ball->radius))
            {
                continue;
            }

            if (isBrick)
            {
                // disable brick similar to entity collision path
                const_cast<Entity&>(e).isCollidable(false);
                const_cast<Entity&>(e).setDisabled(true);
            }

            // Bounce: choose axis with larger penetration heuristic
            const float ex = e.getX();
            const float ey = e.getY();
            float ew = e.getWidth() * e.getScale();
            float eh = e.getHeight() * e.getScale();
            if (const SDL_FRect* bounds = e.component<SDL_FRect>("bounds")) {
                ew = bounds->w * e.getScale();
                eh = bounds->h * e.getScale();
            }

            const float bx0 = ball->x - ball->radius;
            const float by0 = ball->y - ball->radius;
            const float bx1 = ball->x + ball->radius;
            const float by1 = ball->y + ball->radius;
            const float ex1 = ex + ew;
            const float ey1 = ey + eh;

            const float penX = std::min(bx1 - ex, ex1 - bx0);
            const float penY = std::min(by1 - ey, ey1 - by0);

            if (penX > penY)
            {
                ball->vy = -ball->vy;
                // push out vertically
                if (by0 < ey) {
                    ball->y = ey - ball->radius;
                } else {
                    ball->y = ey1 + ball->radius;
                }
            }
            else
            {
                ball->vx = -ball->vx;
                // push out horizontally
                if (bx0 < ex) {
                    ball->x = ex - ball->radius;
                } else {
                    ball->x = ex1 + ball->radius;
                }
            }
        }

        if (!ball->active) {
            if (wasLastBall && onLastBallLost_) {
                onLastBallLost_();
            }
            // 1) destroy object
            alloc.destroy(id, ball);
            // 2) free memory slot
            // 3) remove from active list via swap-and-pop
            activeIDs[i] = activeIDs[activeCount - 1];
            --activeCount;
            // don’t ++i here; we need to check the swapped element
        } else {
            ++i;
        }
    }
}

void ArkanoidBallPool::render(SDL_Renderer* renderer)
{
    for (int i = 0; i < activeCount; ++i) {
        int id = activeIDs[i];
        ArkanoidBall* ball = reinterpret_cast<ArkanoidBall*>(alloc.getPtr(id));
        if (ball && ball->active) {
            ball->render(renderer);
        }
    }
}
