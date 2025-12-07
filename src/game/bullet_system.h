#pragma once

#include <SDL3/SDL.h>

class Entity;

namespace bullet
{

void init(SDL_Renderer* renderer);
void shutdown();

void update(float dtSeconds);
void render(SDL_Renderer* renderer, float cameraOffsetX, float cameraOffsetY);

void spawnFromEntity(const Entity& shooter);
void spawnTowardPoint(const Entity& shooter, float worldX, float worldY);

}
