#pragma once

#include "entity.h"

class Camera
{
public:
    Camera(int w, int h);

    void update(const Entity& entity, int worldWidth, int worldHeight);
    void clampToWorld(int worldWidth, int worldHeight);

    int positionX;
    int positionY;
    int width;
    int height;
};
