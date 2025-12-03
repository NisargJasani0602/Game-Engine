#pragma once

#include "ArkanoidBall.h"
#include "custom_allocator.h"
#include "../entity.h"
#include <functional>

class ArkanoidBallPool
{
public:
    ArkanoidBallPool(int slotSize, int numSlots);
    ~ArkanoidBallPool();

    ArkanoidBallPool(const ArkanoidBallPool&) = delete;
    ArkanoidBallPool& operator=(const ArkanoidBallPool&) = delete;

    ArkanoidBall* spawn(float x, float y, float vx, float vy);

    // Update with optional collision set from world entities (used by Arkanoid scene).
    void update(float dt, float screenW, float screenH, const std::vector<Entity>& colliders);
    void render(SDL_Renderer* renderer);

    void setOnLastBallLost(std::function<void()> cb) { onLastBallLost_ = std::move(cb); }

    int   getActiveCount()   const { return activeCount; }
    int   getCapacity()      const { return capacity; }
    float getUsagePercent()  const
    {
        if (capacity == 0) return 0.0f;
        return (static_cast<float>(activeCount) / static_cast<float>(capacity)) * 100.0f;
    }

private:
    CustomAllocator alloc;
    int*  activeIDs;
    int   activeCount;
    int   capacity;
    std::function<void()> onLastBallLost_;
};
