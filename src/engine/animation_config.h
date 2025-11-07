#pragma once

#include <SDL3/SDL.h>
#include <cstdint>
#include <string>

#include "../engine/entity.h"

inline void applyAnimationConfig(Entity& entity, const char* prefix)
{
    const std::string base(prefix);

    const std::uint64_t* storedPtr = entity.component<std::uint64_t>(base + "_texture_ptr");
    if (!storedPtr || *storedPtr == 0)
    {
        return;
    }

    SDL_Texture* texture = reinterpret_cast<SDL_Texture*>(static_cast<std::uintptr_t>(*storedPtr));
    if (!texture)
    {
        return;
    }

    int columns = 1;
    if (const int* value = entity.component<int>(base + "_cols"))
    {
        columns = *value;
    }

    int rows = 1;
    if (const int* value = entity.component<int>(base + "_rows"))
    {
        rows = *value;
    }

    int delay = 6;
    if (const int* value = entity.component<int>(base + "_delay"))
    {
        delay = *value;
    }

    float textureWidth = 0.0f;
    float textureHeight = 0.0f;
    if (!SDL_GetTextureSize(texture, &textureWidth, &textureHeight))
    {
        return;
    }

    const float frameWidth = columns > 0 ? textureWidth / static_cast<float>(columns) : textureWidth;
    const float frameHeight = rows > 0 ? textureHeight / static_cast<float>(rows) : textureHeight;

    entity.setTexture(texture);
    entity.setFrameColumnCount(columns);
    entity.setFrameRowCount(rows);
    entity.setAnimationDelay(delay);
    entity.setCurrentFrameColumn(0);
    entity.setCurrentFrameRow(0);
    entity.setWidth(frameWidth);
    entity.setHeight(frameHeight);
}
