#pragma once

#include <SDL3/SDL.h>
#include <vector>

#include "entity.h"

class RenderSystem
{
public:
    explicit RenderSystem(SDL_Renderer* renderer = nullptr);

    void setRenderer(SDL_Renderer* renderer);
    SDL_Renderer* renderer() const;

    void render(const std::vector<Entity>& entities, bool paused);

private:
    SDL_Renderer* renderer_ = nullptr;
};

