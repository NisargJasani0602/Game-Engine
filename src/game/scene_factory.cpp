#include "scene_factory.h"

#include <SDL3_image/SDL_image.h>
#include <vector>

namespace scene
{
namespace
{
constexpr int kGameWindowWidth = 1200;
constexpr int kGameWindowHeight = 800;
constexpr float kPlatformHeightFallback = 120.0f;
constexpr float kMovingPlatformWidthFallback = 512.0f;
constexpr float kMovingPlatformHeightFallback = 64.0f;
constexpr float kDroneWidthFallback = 96.0f;
constexpr float kDroneHeightFallback = 96.0f;
constexpr float kPlayerWidthFallback = 80.0f;
constexpr float kPlayerHeightFallback = 180.0f;

static SDL_Texture* loadTexture(SDL_Renderer* renderer, const char* path)
{
    SDL_Texture* tex = IMG_LoadTexture(renderer, path);
    if (!tex)
    {
        SDL_Log("Failed to load %s: %s", path, SDL_GetError());
    }
    return tex;
}

struct Dimensions
{
    float width;
    float height;
};

Dimensions textureDimensions(SDL_Texture* texture, float fallbackWidth, float fallbackHeight)
{
    if (!texture)
    {
        return {fallbackWidth, fallbackHeight};
    }

    float w = 0.0f;
    float h = 0.0f;
    if (SDL_GetTextureSize(texture, &w, &h))
    {
        return {w, h};
    }
    return {fallbackWidth, fallbackHeight};
}

Entity* createCommonEntities(Simulation& simulation,
                             SDL_Texture* platformTexture,
                             SDL_Texture* movingPlatformTexture,
                             SDL_Texture* movingPlatformTexture1,
                             SDL_Texture* movingPlatformTexture2,
                             SDL_Texture* droneTexture,
                             SDL_Texture* playerTexture)
{
    auto platformDims = textureDimensions(platformTexture, static_cast<float>(kGameWindowWidth * 2.0f), kPlatformHeightFallback);
    Entity platform("Platform", -20.0f, static_cast<float>(kGameWindowHeight) - 0.20f * platformDims.height,
                    platformDims.width, platformDims.height, platformTexture,
                    1, 1, 0, false, false, true, [](Entity&){});
    simulation.addEntity(platform);

    auto droneDimsTexture = textureDimensions(droneTexture, kDroneWidthFallback * 8.0f, kDroneHeightFallback * 8.0f);
    float droneFrameWidth = droneDimsTexture.width / 8.0f;
    float droneFrameHeight = droneDimsTexture.height / 8.0f;
    Entity drone("Drone", 30.0f, 450.0f, droneFrameWidth, droneFrameHeight,
                 0, 0, 0, 0, true, false, true, false, true, droneTexture,
                 8, 8, 10, 0.3f, false, [](Entity&){});
    drone.setPathVectors({
        {40.0f, 0.0f, 1000},
        {-40.0f, 0.0f, 1000},
    });
    simulation.addEntity(drone);

    auto movingDims = textureDimensions(movingPlatformTexture, kMovingPlatformWidthFallback, kMovingPlatformHeightFallback);
    Entity movingPlatform("movingPlatform", 10.0f, 550.0f, movingDims.width, movingDims.height,
                          0, 0, 0, 0, true, false, false, true, true, movingPlatformTexture,
                          1, 0, 0, 0.075f, false, [](Entity&){});
    movingPlatform.setPathVectors({
        {25.0f, 0.0f, 2000},
        {-25.0f, 0.0f, 2000},
    });
    simulation.addEntity(movingPlatform);

    auto movingDims1 = textureDimensions(movingPlatformTexture1, kMovingPlatformWidthFallback, kMovingPlatformHeightFallback);
    Entity movingPlatform1("movingPlatform1", static_cast<float>(kGameWindowWidth - 10), 375.0f,
                           movingDims1.width, movingDims1.height,
                           0, 0, 0, 0, true, false, false, true, true, movingPlatformTexture1,
                           1, 0, 0, 0.075f, false, [](Entity&){});
    movingPlatform1.setPathVectors({
        {-25.0f, 0.0f, 2000},
        {25.0f, 0.0f, 2000},
    });
    simulation.addEntity(movingPlatform1);

    auto movingDims2 = textureDimensions(movingPlatformTexture2, kMovingPlatformWidthFallback, kMovingPlatformHeightFallback);
    Entity movingPlatform2("movingPlatform2", static_cast<float>(kGameWindowWidth - 10), 500.0f,
                           movingDims2.width, movingDims2.height,
                           0, 0, 0, 0, true, false, false, true, true, movingPlatformTexture2,
                           1, 0, 0, 0.075f, false, [](Entity&){});
    movingPlatform2.setPathVectors({
        {-25.0f, 0.0f, 2000},
        {25.0f, 0.0f, 2000},
    });
    simulation.addEntity(movingPlatform2);

    auto playerDimsTexture = textureDimensions(playerTexture, kPlayerWidthFallback * 4.0f, kPlayerHeightFallback);
    float playerFrameWidth = playerDimsTexture.width / 4.0f;
    float playerFrameHeight = playerDimsTexture.height;
    Entity player("Player", static_cast<float>(2 * kGameWindowWidth / 3), static_cast<float>(kGameWindowHeight / 3),
                  playerFrameWidth, playerFrameHeight,
                  0, 0, 0, 0, true, true, false, false, true, playerTexture,
                  4, 1, 20, 1.5f, true, [](Entity&){});
    return simulation.addEntity(player);
}

} // namespace

Entity* populateClientScene(Simulation& simulation, SDL_Renderer* renderer)
{
    SDL_Texture* platformTexture = loadTexture(renderer, "media/wilderkin_platform_basicground_idle.png");
    SDL_Texture* droneTexture = loadTexture(renderer, "media/cyberpunk_enemy_drone_move.png");
    SDL_Texture* movingPlatformTexture = loadTexture(renderer, "media/wilderkin_platform_basicground_idle.png");
    SDL_Texture* movingPlatformTexture1 = loadTexture(renderer, "media/wilderkin_platform_basicground_idle.png");
    SDL_Texture* movingPlatformTexture2 = loadTexture(renderer, "media/wilderkin_platform_basicground_idle.png");
    SDL_Texture* playerTexture = loadTexture(renderer, "media/darkworld_character_cainhurst_right.png");

    return createCommonEntities(simulation, platformTexture, movingPlatformTexture,
                                movingPlatformTexture1, movingPlatformTexture2, droneTexture, playerTexture);
}

Entity* populateServerScene(Simulation& simulation)
{
    return createCommonEntities(simulation, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
}

} // namespace scene
