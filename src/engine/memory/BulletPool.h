#ifndef BULLETPOOL_HPP
#define BULLETPOOL_HPP

#include "../../game/Bullet.h"
#include "custom_allocator.h"

/**
 * BulletPool: Manages a pool of bullets using a custom allocator
 */
class BulletPool {
public:
    /**
     * Constructor: Initialize the bullet pool
     */
    BulletPool(int slotSize, int numSlots);
    
    /**
     * Destructor: Cleans up pool resources
     */
    ~BulletPool();

    /**
     * Spawn a new bullet
     * @return Pointer to new bullet, or nullptr if pool is full
     */
    Bullet* spawn(float x,
                  float y,
                  float vx,
                  float vy,
                  SDL_Texture* texture = nullptr,
                  int columns = 1,
                  float frameDuration = 0.08f,
                  float frameWidth = 0.0f,
                  float frameHeight = 0.0f);

    /**
     * Update all active bullets
     */
    void update(float dt);

    /**
     * Render all active bullets
     */
    void render(SDL_Renderer* renderer, float cameraOffsetX = 0.0f, float cameraOffsetY = 0.0f);

    /**
     * Get pool statistics
     */
    int getActiveCount() const { return activeCount; }
    int getCapacity() const { return capacity; }
    float getUsagePercent() const { return alloc.getUsagePercent(); }

private:
    CustomAllocator alloc;
    int* activeIDs;       // Dynamically allocated array of active IDs
    int activeCount;      // Number of active bullets
    int capacity;         // Total pool capacity
};

#endif // BULLETPOOL_HPP
