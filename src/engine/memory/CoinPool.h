#pragma once

#include <SDL3/SDL.h>
#include "../entity.h"
#include "custom_allocator.h"

class CoinPool
{
public:
    CoinPool(int slotSize, int numSlots);
    ~CoinPool();

    CoinPool(const CoinPool&) = delete;
    CoinPool& operator=(const CoinPool&) = delete;

    // Placement-new an Entity inside the pool. Returns nullptr if full.
    Entity* spawn(float x, float y, float w, float h, SDL_Texture* tex, int& outId);
    void destroy(int id, Entity* coin);

private:
    CustomAllocator alloc_;
    int capacity_;
};
