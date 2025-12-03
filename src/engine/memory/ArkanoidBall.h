#pragma once
#include <SDL3/SDL.h>

struct ArkanoidBall
{
    float x;
    float y;
    float vx;
    float vy;
    float radius;
    bool  active;

    ArkanoidBall(float startX, float startY, float velX, float velY, float r = 6.0f)
        : x(startX)
        , y(startY)
        , vx(velX)
        , vy(velY)
        , radius(r)
        , active(true)
    {}

    void update(float dt, float screenW, float screenH)
    {
        if (!active) return;

        x += vx * dt;
        y += vy * dt;

        // Simple wall bounce – you can later hook this into your Entity/Physics.
        if (x - radius < 0.0f) {
            x = radius;
            vx = -vx;
        } else if (x + radius > screenW) {
            x = screenW - radius;
            vx = -vx;
        }

        if (y - radius < 0.0f) {
            y = radius;
            vy = -vy;
        } else if (y + radius > screenH) {
            // Fell below the screen – deactivate this ball
            active = false;
        }
    }

    void render(SDL_Renderer* renderer) const
    {
        if (!active) return;

        SDL_FRect rect;
        rect.x = x - radius;
        rect.y = y - radius;
        rect.w = radius * 2.0f;
        rect.h = radius * 2.0f;

        // Simple white ball. You can style this later.
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        SDL_RenderFillRect(renderer, &rect);
    }
};
