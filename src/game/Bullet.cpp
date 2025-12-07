#include "Bullet.h"

Bullet::Bullet(float startX,
               float startY,
               float velX,
               float velY,
               SDL_Texture* tex,
               int frameColumns,
               float frameDurationSeconds,
               float frameWidth,
               float frameHeight)
    : x(startX)
    , y(startY)
    , vx(velX)
    , vy(velY)
    , active(true)
    , size(12)
    , width(frameWidth > 0.0f ? frameWidth : static_cast<float>(size))
    , height(frameHeight > 0.0f ? frameHeight : static_cast<float>(size))
    , columns(frameColumns > 0 ? frameColumns : 1)
    , currentFrame(0)
    , frameTimer(0.0f)
    , frameDuration(frameDurationSeconds > 0.0f ? frameDurationSeconds : 0.08f)
    , texture(tex)
{
}

Bullet::~Bullet() = default;

void Bullet::update(float dt) {
    // Move bullet
    x += vx * dt;
    y += vy * dt;

    if (texture && columns > 1) {
        frameTimer += dt;
        while (frameTimer >= frameDuration) {
            frameTimer -= frameDuration;
            currentFrame = (currentFrame + 1) % columns;
        }
    }

    const float kMaxDistance = 4000.0f;
    if (x < -kMaxDistance || y < -kMaxDistance || x > kMaxDistance || y > kMaxDistance) {
        active = false;
    }
}

void Bullet::render(SDL_Renderer* renderer, float cameraOffsetX, float cameraOffsetY) {
    const float renderX = x - cameraOffsetX;
    const float renderY = y - cameraOffsetY;
    const float w = width > 0.0f ? width : static_cast<float>(size);
    const float h = height > 0.0f ? height : static_cast<float>(size);
    SDL_FRect rect = {renderX - w / 2.0f, renderY - h / 2.0f, w, h};

    if (texture) {
        SDL_FRect src{};
        if (columns > 1) {
            float texW = 0.0f;
            float texH = 0.0f;
            if (SDL_GetTextureSize(texture, &texW, &texH) && texW > 0.0f && texH > 0.0f) {
                const float frameW = texW / static_cast<float>(columns);
                src = SDL_FRect{frameW * static_cast<float>(currentFrame), 0.0f, frameW, texH};
            }
        }
        SDL_RenderTexture(renderer, texture, (src.w > 0.0f && src.h > 0.0f) ? &src : nullptr, &rect);
        return;
    }

    SDL_SetRenderDrawColor(renderer, 255, 255, 0, 255);
    SDL_RenderFillRect(renderer, &rect);
}
