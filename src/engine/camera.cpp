#include "camera.h"

#include <algorithm>
#include <cmath>

Camera::Camera(int w, int h)
    : positionX(0)
    , positionY(0)
    , width(std::max(1, w))
    , height(std::max(1, h))
{
}

void Camera::update(const Entity& entity, int worldWidth, int worldHeight)
{
    const float scaledWidth = entity.getWidth() * entity.getScale();
    const float scaledHeight = entity.getHeight() * entity.getScale();

    const float targetCenterX = entity.getX() + scaledWidth * 0.5f;
    const float targetCenterY = entity.getY() + scaledHeight * 0.5f;

    const float targetX = targetCenterX - static_cast<float>(width) * 0.5f;
    const float targetY = targetCenterY - static_cast<float>(height) * 0.5f;

    positionX = static_cast<int>(std::lround(targetX));
    positionY = static_cast<int>(std::lround(targetY));

    clampToWorld(worldWidth, worldHeight);
}

void Camera::clampToWorld(int worldWidth, int worldHeight)
{
    if (worldWidth <= 0 || worldHeight <= 0)
    {
        positionX = 0;
        positionY = 0;
        return;
    }

    const int maxX = std::max(0, worldWidth - width);
    const int maxY = std::max(0, worldHeight - height);

    const auto clampValue = [](int value, int minValue, int maxValue) {
        return std::max(minValue, std::min(value, maxValue));
    };

    positionX = clampValue(positionX, 0, maxX);
    positionY = clampValue(positionY, 0, maxY);
}
