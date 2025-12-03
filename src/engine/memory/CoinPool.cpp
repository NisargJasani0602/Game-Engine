#include "CoinPool.h"

#include <new>

CoinPool::CoinPool(int slotSize, int numSlots)
    : alloc_((slotSize < static_cast<int>(sizeof(Entity))) ? static_cast<int>(sizeof(Entity)) : slotSize,
             (numSlots > 0) ? numSlots : 0)
    , capacity_((numSlots > 0) ? numSlots : 0)
{
}

CoinPool::~CoinPool() = default;

Entity* CoinPool::spawn(float x, float y, float w, float h, SDL_Texture* tex, int& outId)
{
    outId = -1;
    Entity* coin = alloc_.construct<Entity>(outId,
        "Coin",
        x, y,
        w, h,
        0, 0, 0, 0,
        true,  // movable
        false, // controllable
        false,
        false,
        true,  // collidable
        tex,
        10, 1,
        10,     // anim delay
        0.15f,   // scale
        true,   // isAffectedByGravity
        [](Entity& self) {
            self.isCollidable(false);
            self.setDisabled(true);
        });

    if (coin)
    {
        coin->setComponent("collectible", true);
        coin->setComponent("value", static_cast<std::uint32_t>(1));
    }

    return coin;
}

void CoinPool::destroy(int id, Entity* coin)
{
    alloc_.destroy(id, coin);
}
