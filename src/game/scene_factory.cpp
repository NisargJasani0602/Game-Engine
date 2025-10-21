#include "scene_factory.h"

#include <SDL3_image/SDL_image.h>
#include <cstdint>
#include <string>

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

struct Dimensions
{
    float width;
    float height;
};

struct SceneAssets
{
    SDL_Texture* platform = nullptr;
    SDL_Texture* movingPlatform = nullptr;
    SDL_Texture* movingPlatform1 = nullptr;
    SDL_Texture* movingPlatform2 = nullptr;
    SDL_Texture* drone = nullptr;
    SDL_Texture* player = nullptr;
    SDL_Texture* coin = nullptr;
};

static SDL_Texture* loadTexture(SDL_Renderer* renderer, const char* path)
{
    SDL_Texture* tex = IMG_LoadTexture(renderer, path);
    if (!tex)
    {
        SDL_Log("Failed to load %s: %s", path, SDL_GetError());
    }
    return tex;
}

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
static Dimensions imageDimensionsFromFile(const char* path, float fallbackWidth, float fallbackHeight)
{
    SDL_Surface* surface = IMG_Load(path);
    if (!surface)
    {
        return {fallbackWidth, fallbackHeight};
    }
    float w = static_cast<float>(surface->w);
    float h = static_cast<float>(surface->h);
    SDL_DestroySurface(surface);
    return {w, h};
}

void populateEnvironmentEntities(Simulation& simulation, const SceneAssets& assets, bool withBehavior)
{
    auto platformDims = assets.platform
                        ? textureDimensions(assets.platform,
                                            static_cast<float>(kGameWindowWidth * 2.0f),
                                            kPlatformHeightFallback)
                        : imageDimensionsFromFile("media/wilderkin_platform_basicground_idle.png",
                                                  static_cast<float>(kGameWindowWidth * 2.0f),
                                                  kPlatformHeightFallback);
    Entity platform("Platform", -20.0f,
                    static_cast<float>(kGameWindowHeight) - 0.20f * platformDims.height,
                    platformDims.width, platformDims.height, assets.platform,
                    1, 1, 0, false, false, true, [](Entity&){});
    simulation.addEntity(platform);

    Entity platformRight("PlatformRight",
                         platform.getX() + platformDims.width + 240.0f,
                         platform.getY(),
                         platformDims.width, platformDims.height,
                         assets.platform,
                         1, 1, 0, false, false, true, [](Entity&){});
    simulation.addEntity(platformRight);

    auto droneDimsTexture = assets.drone
                            ? textureDimensions(assets.drone,
                                               kDroneWidthFallback * 8.0f,
                                               kDroneHeightFallback * 8.0f)
                            : imageDimensionsFromFile("media/cyberpunk_enemy_drone_move.png",
                                                      kDroneWidthFallback * 8.0f,
                                                      kDroneHeightFallback * 8.0f);
    float droneFrameWidth = droneDimsTexture.width / 8.0f;
    float droneFrameHeight = droneDimsTexture.height / 8.0f;
    Entity drone("Drone", 30.0f, 450.0f, droneFrameWidth, droneFrameHeight,
                 0, 0, 0, 0, true, false, true, false, true, assets.drone,
                 8, 8, 10, 0.3f, false, [](Entity&){});
    if (withBehavior)
    {
        drone.setPathVectors({
            {40.0f, 0.0f, 1000},
            {-40.0f, 0.0f, 1000},
        });
    }
    simulation.addEntity(drone);

    auto movingDims = assets.movingPlatform
                       ? textureDimensions(assets.movingPlatform,
                                          kMovingPlatformWidthFallback,
                                          kMovingPlatformHeightFallback)
                       : imageDimensionsFromFile("media/wilderkin_platform_basicground_idle.png",
                                                 kMovingPlatformWidthFallback,
                                                 kMovingPlatformHeightFallback);
    Entity movingPlatform("movingPlatform", 10.0f, 250.0f, movingDims.width, movingDims.height,
                          0, 0, 0, 0, true, false, false, true, true, assets.movingPlatform,
                          1, 0, 0, 0.075f, false, [](Entity&){});
    if (withBehavior)
    {
        movingPlatform.setPathVectors({
            {25.0f, 0.0f, 2000},
            {-25.0f, 0.0f, 2000},
        });
    }
    simulation.addEntity(movingPlatform);

    Entity movingPlatformVertical("movingPlatformVertical", 250.0f, 600.0f, movingDims.width, movingDims.height * 0.5f,
                                  0, 0, 0, 0, true, false, false, true, true, assets.movingPlatform,
                                  1, 0, 0, 0.075f, false, [](Entity&){});
    if (withBehavior)
    {
        movingPlatformVertical.setPathVectors({
            {0.0f, -25.0f, 2000},
            {0.0f, 25.0f, 2000},
        });
    }
    simulation.addEntity(movingPlatformVertical);

    auto movingDims1 = assets.movingPlatform1
                        ? textureDimensions(assets.movingPlatform1,
                                           kMovingPlatformWidthFallback,
                                           kMovingPlatformHeightFallback)
                        : imageDimensionsFromFile("media/wilderkin_platform_basicground_idle.png",
                                                  kMovingPlatformWidthFallback,
                                                  kMovingPlatformHeightFallback);
    Entity movingPlatform1("movingPlatform1", static_cast<float>(kGameWindowWidth)/3.0, 375.0f,
                           movingDims1.width, movingDims1.height,
                           0, 0, 0, 0, true, false, false, true, true, assets.movingPlatform1,
                           1, 0, 0, 0.075f, false, [](Entity&){});
    if (withBehavior)
    {
        movingPlatform1.setPathVectors({
            {25.0f, 0.0f, 1000},
            {-25.0f, 0.0f, 1000},
        });
    }
    simulation.addEntity(movingPlatform1);

    auto movingDims2 = assets.movingPlatform2
                        ? textureDimensions(assets.movingPlatform2,
                                           kMovingPlatformWidthFallback,
                                           kMovingPlatformHeightFallback)
                        : imageDimensionsFromFile("media/wilderkin_platform_basicground_idle.png",
                                                  kMovingPlatformWidthFallback,
                                                  kMovingPlatformHeightFallback);
    Entity movingPlatform2("movingPlatform2", static_cast<float>(kGameWindowWidth - 10), 550.0f,
                           movingDims2.width, movingDims2.height,
                           0, 0, 0, 0, true, false, false, true, true, assets.movingPlatform2,
                           1, 0, 0, 0.075f, false, [](Entity&){});
    if (withBehavior)
    {
        movingPlatform2.setPathVectors({
            {-25.0f, 0.0f, 2000},
            {25.0f, 0.0f, 2000},
        });
    }
    simulation.addEntity(movingPlatform2);

    auto coinImageDims = imageDimensionsFromFile("media/coin.png", 32.0f, 32.0f);
    auto coinTexDims = assets.coin ? textureDimensions(assets.coin, coinImageDims.width, coinImageDims.height)
                                   : coinImageDims;
    const float coinFrameCols = 10.0f;
    const float coinFrameW = coinTexDims.width / coinFrameCols;
    const float coinFrameH = coinTexDims.height;

    auto makeCoin = [&](float x, float y) {
        Entity coin(
            "Coin", x, y,
            coinFrameW, coinFrameH,
            0.0f, 0.0f, 0.0f, 0.0f,
            true, false,
            false, false, true,
            assets.coin,
            10, 1, 10,
            0.2f, true,
            [](Entity& self){ self.isCollidable(false); self.setDisabled(true); }
        );
        coin.setComponent("collectible", true);
        coin.setComponent("value", static_cast<std::uint32_t>(1));
        return coin;
    };

    simulation.addEntity(makeCoin(200.0f, 600.0f));
    simulation.addEntity(makeCoin(550.0f, 600.0f));
    simulation.addEntity(makeCoin(900.0f, 600.0f));
}

Entity* createPlayerEntity(Simulation& simulation, const SceneAssets& assets)
{
    auto playerDimsTexture = assets.player
                              ? textureDimensions(assets.player,
                                                 kPlayerWidthFallback * 4.0f,
                                                 kPlayerHeightFallback)
                              : imageDimensionsFromFile("media/darkworld_character_cainhurst_right.png",
                                                        kPlayerWidthFallback * 4.0f,
                                                        kPlayerHeightFallback);
    float playerFrameWidth = playerDimsTexture.width / 4.0f;
    float playerFrameHeight = playerDimsTexture.height;
    Entity player("Player",
                  static_cast<float>(2 * kGameWindowWidth / 3),
                  - static_cast<float>(kGameWindowHeight / 3),
                  playerFrameWidth, playerFrameHeight,
                  0, 0, 0, 0, true, true, false, false, true, assets.player,
                  4, 1, 20, 1.5f, true, [](Entity&){});
    player.setComponent("role", std::string("player"));
    player.setComponent("moveable", true);
    return simulation.addEntity(player);
}

}

Entity* populateClientScene(Simulation& simulation, SDL_Renderer* renderer)
{
    SceneAssets assets;
    assets.platform = loadTexture(renderer, "media/wilderkin_platform_basicground_idle.png");
    assets.drone = loadTexture(renderer, "media/cyberpunk_enemy_drone_move.png");
    assets.movingPlatform = loadTexture(renderer, "media/wilderkin_platform_basicground_idle.png");
    assets.movingPlatform1 = loadTexture(renderer, "media/wilderkin_platform_basicground_idle.png");
    assets.movingPlatform2 = loadTexture(renderer, "media/wilderkin_platform_basicground_idle.png");
    assets.coin = loadTexture(renderer, "media/coin.png");
    assets.player = loadTexture(renderer, "media/darkworld_character_cainhurst_right.png");

    populateEnvironmentEntities(simulation, assets, false);
    return createPlayerEntity(simulation, assets);
}

void populateServerEnvironment(Simulation& simulation)
{
    SceneAssets serverAssets;
    populateEnvironmentEntities(simulation, serverAssets, true);
}

Entity* spawnServerPlayer(Simulation& simulation, PlayerId preferred)
{
    Dimensions dims = imageDimensionsFromFile("media/darkworld_character_cainhurst_right.png",
                                              kPlayerWidthFallback * 4.0f,
                                              kPlayerHeightFallback);
    const float frameW = dims.width / 4.0f;
    const float frameH = dims.height;
    std::string name = "Player_" + std::to_string(preferred.value == 0 ? 0 : preferred.value);

    Entity player(name,
                  static_cast<float>(2 * kGameWindowWidth / 3),
                  static_cast<float>(kGameWindowHeight / 3),
                  frameW, frameH,
                  0, 0, 0, 0,  true,  true,
                   false,  false,  true,
                   nullptr,
                   4,  1,  20,
                   1.5f,  true,
                  [](Entity&){});
    player.setComponent("role", std::string("server_player"));
    player.setComponent("moveable", true);

    Entity* added = simulation.addEntity(player);
    if (added)
    {
        added->setScale(1.5f);
        simulation.registerPlayer(added, preferred);
    }
    return added;
}

Entity* spawnClientRemotePlayer(Simulation& simulation, SDL_Renderer* renderer, PlayerId id)
{
    static SDL_Texture* remoteTexture = nullptr;
    if (!remoteTexture && renderer)
    {
        remoteTexture = loadTexture(renderer, "media/darkworld_character_cainhurst_right.png");
    }

    SceneAssets assets;
    assets.player = remoteTexture;

    auto playerDimsTexture = textureDimensions(assets.player,
                                              kPlayerWidthFallback * 4.0f,
                                              kPlayerHeightFallback);
    float playerFrameWidth = playerDimsTexture.width / 4.0f;
    float playerFrameHeight = playerDimsTexture.height;
    std::string name = "RemotePlayer_" + std::to_string(id.value);
    Entity remote(name,
                  0.0f,
                  0.0f,
                  playerFrameWidth,
                  playerFrameHeight,
                  0, 0, 0, 0, true, false, false, false, true, assets.player,
                  4, 1, 20, 1.5f, false, [](Entity&){});
    remote.setComponent("role", std::string("remote_player"));
    Entity* entity = simulation.addEntity(remote);
    if (entity)
    {
        entity->setControllable(false);
        entity->setMovable(true);
        entity->setisAffectedByGravity(false);
        entity->isCollidable(false);
    }
    return entity;
}

}
