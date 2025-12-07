#include "bullet_system.h"

#include <SDL3/SDL_log.h>
#include <SDL3_image/SDL_image.h>
#include <algorithm>
#include <memory>

#include "../engine/entity.h"
#include "../engine/memory/BulletPool.h"

namespace
{
constexpr int kPoolCapacity = 256;
constexpr float kBulletSpeed = 900.0f;
// Positive moves the muzzle down relative to the sprite center so it looks like it comes from the hand.
constexpr float kMuzzleOffsetY = 22.0f;
constexpr int kFireballColumns = 5;
constexpr float kFireballFrameDuration = 0.07f;

std::unique_ptr<BulletPool> gPool;
SDL_Texture* gFireballTexture = nullptr;
float gFireballFrameW = 0.0f;
float gFireballFrameH = 0.0f;

int textureSize(SDL_Texture* texture)
{
    float w = 0.0f;
    float h = 0.0f;
    if (texture && SDL_GetTextureSize(texture, &w, &h) && w > 0.0f && h > 0.0f)
    {
        return static_cast<int>(std::max(w, h));
    }
    return 12;
}

float facingDir(const Entity& shooter)
{
    const Entity::InputCommand& input = shooter.getInputCommand();
    if (input.moveLeft && !input.moveRight)
    {
        return -1.0f;
    }
    if (input.moveRight && !input.moveLeft)
    {
        return 1.0f;
    }
    return shooter.getVelocityX() < 0.0f ? -1.0f : 1.0f;
}
}

namespace bullet
{

void init(SDL_Renderer* renderer)
{
    if (!gPool)
    {
        gPool = std::make_unique<BulletPool>(sizeof(Bullet), kPoolCapacity);
    }
    if (!gFireballTexture && renderer)
    {
        gFireballTexture = IMG_LoadTexture(renderer, "media/fireball.png");
        if (!gFireballTexture)
        {
            SDL_Log("Failed to load fireball texture: %s", SDL_GetError());
        }
        else
        {
            float texW = 0.0f;
            float texH = 0.0f;
            if (SDL_GetTextureSize(gFireballTexture, &texW, &texH) && texW > 0.0f && texH > 0.0f)
            {
                gFireballFrameW = texW / static_cast<float>(kFireballColumns);
                gFireballFrameH = texH;
            }
        }
    }
}

void shutdown()
{
    if (gFireballTexture)
    {
        SDL_DestroyTexture(gFireballTexture);
        gFireballTexture = nullptr;
    }
    gPool.reset();
}

void update(float dtSeconds)
{
    if (gPool)
    {
        gPool->update(dtSeconds);
    }
}

void render(SDL_Renderer* renderer, float cameraOffsetX, float cameraOffsetY)
{
    if (gPool && renderer)
    {
        gPool->render(renderer, cameraOffsetX, cameraOffsetY);
    }
}

void spawnFromEntity(const Entity& shooter)
{
    if (!gPool)
    {
        return;
    }

    const float dir = facingDir(shooter);
    const float scale = shooter.getScale();
    const float originX = shooter.getX() + shooter.getWidth() * scale * 0.5f;
    const float originY = shooter.getY() + shooter.getHeight() * scale * 0.5f + kMuzzleOffsetY;
    const float vx = dir * kBulletSpeed;
    const float vy = 0.0f;

    if (Bullet* bullet = gPool->spawn(originX, originY, vx, vy,
                                      gFireballTexture,
                                      kFireballColumns,
                                      kFireballFrameDuration,
                                      gFireballFrameW,
                                      gFireballFrameH))
    {
        bullet->size = textureSize(gFireballTexture);
    }
}

void spawnTowardPoint(const Entity& shooter, float worldX, float worldY)
{
    if (!gPool)
    {
        return;
    }

    const float scale = shooter.getScale();
    const float originX = shooter.getX() + shooter.getWidth() * scale * 0.5f;
    const float originY = shooter.getY() + shooter.getHeight() * scale * 0.5f + kMuzzleOffsetY;
    float dx = worldX - originX;
    float dy = worldY - originY;
    float len = SDL_sqrtf(dx * dx + dy * dy);
    if (len < 0.0001f)
    {
        dx = 1.0f;
        dy = 0.0f;
        len = 1.0f;
    }
    const float vx = (dx / len) * kBulletSpeed;
    const float vy = (dy / len) * kBulletSpeed;

    if (Bullet* bullet = gPool->spawn(originX, originY, vx, vy,
                                      gFireballTexture,
                                      kFireballColumns,
                                      kFireballFrameDuration,
                                      gFireballFrameW,
                                      gFireballFrameH))
    {
        bullet->size = textureSize(gFireballTexture);
    }
}

}
