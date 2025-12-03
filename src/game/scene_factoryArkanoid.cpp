#include "scene_factory.h"

#include <SDL3_image/SDL_image.h>
#include <array>
#include <cstdint>
#include <string>

#include "../engine/animation_config.h"

namespace scene
{
namespace
{

constexpr float kGameWindowWidth = 1200.0f;
constexpr float kGameWindowHeight = 800.0f;

constexpr float kBoundaryThickness = 32.0f;
constexpr float kBrickWidthFallback = 64.0f;
constexpr float kBrickHeightFallback = 24.0f;
constexpr float kPaddleWidthFallback = 168.0f;
constexpr float kPaddleHeightFallback = 32.0f;
constexpr float kBallSizeFallback = 28.0f;
constexpr float kPaddleBottomOffset = 48.0f;
constexpr float kBrickStartY = 120.0f;
constexpr float kBrickVerticalSpacing = 6.0f;
constexpr float kBrickHorizontalSpacing = 6.0f;
constexpr float kBrickScale = 1.35f;

constexpr const char* kTexturePathVaus = "media/Arkanoid/VausSpaceCraft.png";
constexpr const char* kTexturePathVausLarge = "media/Arkanoid/VausSpaceCraftLarge.png";
constexpr const char* kTexturePathEnergyBall = "media/Arkanoid/EnergyBall.png";
constexpr const char* kTexturePathBlueWall = "media/Arkanoid/BlueWall.png";
constexpr const char* kTexturePathGreenWall = "media/Arkanoid/GreenWall.png";
constexpr const char* kTexturePathOrangeWall = "media/Arkanoid/OrangeWall.png";
constexpr const char* kTexturePathRedWall = "media/Arkanoid/RedWall.png";
constexpr const char* kTexturePathYellowWall = "media/Arkanoid/YellowWall.png";
constexpr const char* kTexturePathPinkWall = "media/Arkanoid/PinkWall.png";
constexpr const char* kTexturePathWhiteWall = "media/Arkanoid/WhiteWall.png";
constexpr const char* kTexturePathLightBlueWall = "media/Arkanoid/LightBlueWall.png";
constexpr const char* kTexturePathGoldWall = "media/Arkanoid/GoldWall.png";
constexpr const char* kTexturePathSilverWall = "media/Arkanoid/SilverWall.png";

struct Dimensions
{
    float width;
    float height;
};

struct SceneAssets
{
    SDL_Texture* vausSpaceCraftLarge = nullptr;
    SDL_Texture* vausSpaceCraft = nullptr;
    SDL_Texture* energyBall = nullptr;
    SDL_Texture* blueWall = nullptr;
    SDL_Texture* greenWall = nullptr;
    SDL_Texture* orangeWall = nullptr;
    SDL_Texture* redWall = nullptr;
    SDL_Texture* yellowWall = nullptr;
    SDL_Texture* pinkWall = nullptr;
    SDL_Texture* whiteWall = nullptr;
    SDL_Texture* lightBlueWall = nullptr;
    SDL_Texture* goldWall = nullptr;
    SDL_Texture* silverWall = nullptr;
};

static SDL_Texture* loadTexture(SDL_Renderer* renderer, const char* path)
{
    if (!renderer || !path)
    {
        return nullptr;
    }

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
        return {static_cast<float>(w), static_cast<float>(h)};
    }
    return {fallbackWidth, fallbackHeight};
}

Dimensions imageDimensionsFromFile(const char* path, float fallbackWidth, float fallbackHeight)
{
    SDL_Surface* surface = path ? IMG_Load(path) : nullptr;
    if (!surface)
    {
        return {fallbackWidth, fallbackHeight};
    }
    Dimensions dims{static_cast<float>(surface->w), static_cast<float>(surface->h)};
    SDL_DestroySurface(surface);
    return dims;
}

Dimensions fallbackDimensions(SDL_Texture* texture,
                              const char* fallbackPath,
                              float fallbackWidth,
                              float fallbackHeight)
{
    if (texture)
    {
        return textureDimensions(texture, fallbackWidth, fallbackHeight);
    }
    return imageDimensionsFromFile(fallbackPath, fallbackWidth, fallbackHeight);
}

void addBoardBackdrop(Simulation& simulation, const SceneAssets& assets)
{
    SDL_Texture* background = assets.lightBlueWall ? assets.lightBlueWall : assets.whiteWall;
    if (!background)
    {
        return;
    }

    const Dimensions dims = textureDimensions(background, kGameWindowWidth, kGameWindowHeight);
    Entity board("ArkanoidBoard",
                 0.0f,
                 0.0f,
                 dims.width,
                 dims.height,
                 background,
                 1,
                 1,
                 0,
                 false,
                 false,
                 false,
                 [](Entity&){});
    board.setWidth(kGameWindowWidth);
    board.setHeight(kGameWindowHeight);
    SDL_FRect renderBounds{0.0f, 0.0f, kGameWindowWidth, kGameWindowHeight};
    board.setComponent("render_bounds", renderBounds);
    board.isCollidable(false);
    board.setComponent("background", true);
    board.setComponent("disable_parallax_background", true);
    board.setComponent("lock_camera", true);
    board.setComponent("lock_camera_position", SDL_FPoint{0.0f, 0.0f});
    simulation.addEntity(board);
}

void addBoundaries(Simulation& simulation, const SceneAssets& assets)
{
    SDL_Texture* boundaryTexture = assets.silverWall ? assets.silverWall : assets.whiteWall;
    auto makeWall = [&](const char* name, float x, float y, float width, float height) {
        Entity wall(name,
                    x,
                    y,
                    width,
                    height,
                    boundaryTexture,
                    1,
                    1,
                    0,
                    false,
                    false,
                    true,
                    [](Entity&){});
        wall.isCollidable(true);
        simulation.addEntity(wall);
    };

    makeWall("TopWall", 0.0f, 0.0f, kGameWindowWidth, kBoundaryThickness);
    makeWall("BottomWall", 0.0f, kGameWindowHeight - kBoundaryThickness, kGameWindowWidth, kBoundaryThickness);
    makeWall("LeftWall", -kBoundaryThickness, 0.0f, kBoundaryThickness, kGameWindowHeight);
    makeWall("RightWall", kGameWindowWidth - kBoundaryThickness, 0.0f, kBoundaryThickness, kGameWindowHeight);
}

void addBrickRows(Simulation& simulation, const SceneAssets& assets)
{
    struct BrickRowConfig
    {
        const char* namePrefix;
        SDL_Texture* texture;
        const char* fallbackPath;
        int count;
    };

    const std::array<BrickRowConfig, 9> rows{{
        {"SilverRow", assets.silverWall, kTexturePathSilverWall, 12},
        {"GoldRow", assets.goldWall, kTexturePathGoldWall, 12},
        {"BlueRow", assets.blueWall, kTexturePathBlueWall, 12},
        {"GreenRow", assets.greenWall, kTexturePathGreenWall, 12},
        {"LightBlueRow", assets.lightBlueWall, kTexturePathLightBlueWall, 12},
        {"YellowRow", assets.yellowWall, kTexturePathYellowWall, 12},
        {"PinkRow", assets.pinkWall, kTexturePathPinkWall, 12},
        {"OrangeRow", assets.orangeWall, kTexturePathOrangeWall, 12},
        {"RedRow", assets.redWall, kTexturePathRedWall, 12},
    }};

    const float scaledSpacingX = kBrickHorizontalSpacing * kBrickScale;
    const float scaledSpacingY = kBrickVerticalSpacing * kBrickScale;
    float y = kBrickStartY;
    for (const auto& row : rows)
    {
        const Dimensions brickDims = fallbackDimensions(row.texture,
                                                        row.fallbackPath,
                                                        kBrickWidthFallback,
                                                        kBrickHeightFallback);
        const float scaledWidth = brickDims.width * kBrickScale;
        const float scaledHeight = brickDims.height * kBrickScale;
        const float rowWidth = row.count * scaledWidth +
                               (row.count > 1 ? (row.count - 1) * scaledSpacingX : 0.0f);
        float x = (kGameWindowWidth - rowWidth) * 0.5f;

        for (int i = 0; i < row.count; ++i)
        {
            std::string name = row.namePrefix + std::string("_") + std::to_string(i);
            Entity brick(name,
                         x,
                         y,
                         scaledWidth,
                         scaledHeight,
                         row.texture,
                         1,
                         1,
                         0,
                         false,
                         false,
                         true,
                         [](Entity&){});
            brick.isCollidable(true);
            brick.setComponent("arkanoid_brick", true);
            simulation.addEntity(brick);
            x += scaledWidth + scaledSpacingX;
        }
        y += scaledHeight + scaledSpacingY;
    }
}

void addDecorations(Simulation& simulation, const SceneAssets& assets)
{
    if (!assets.energyBall)
    {
        return;
    }

    const Dimensions ballDims = fallbackDimensions(assets.energyBall,
                                                   kTexturePathEnergyBall,
                                                   kBallSizeFallback,
                                                   kBallSizeFallback);
    const float ballX = (kGameWindowWidth - ballDims.width) * 0.5f;
    const float ballY = kGameWindowHeight - kPaddleBottomOffset - ballDims.height - 80.0f;
    Entity ball("EnergyBall",
                ballX,
                ballY,
                ballDims.width,
                ballDims.height,
                0.0f,
                0.0f,
                0.0f,
                0.0f,
                true,
                false,
                false,
                false,
                false,
                assets.energyBall,
                1,
                1,
                0,
                1.0f,
                false,
                [](Entity&){});
    ball.isCollidable(false);
    ball.setComponent("arkanoid_ball", true);
    ball.setComponent("client_simulated", true);
    ball.setPathVectors({
        {220.0f, -220.0f, 160},
        {220.0f, 220.0f, 160},
        {-220.0f, 220.0f, 160},
        {-220.0f, -220.0f, 160},
    });
    ball.setNextPathVectorIndex(0);
    ball.setPathVectorUpdatesRemaining(0);
    simulation.addEntity(ball);
}

Entity* createPlayerEntity(Simulation& simulation, const SceneAssets& assets)
{
    SDL_Texture* paddleTexture = assets.vausSpaceCraftLarge ? assets.vausSpaceCraftLarge
                                                            : assets.vausSpaceCraft;
    const char* paddlePath = paddleTexture == assets.vausSpaceCraftLarge
                                 ? kTexturePathVausLarge
                                 : kTexturePathVaus;
    const Dimensions paddleDims = fallbackDimensions(paddleTexture,
                                                     paddlePath,
                                                     kPaddleWidthFallback,
                                                     kPaddleHeightFallback);

    const float startX = (kGameWindowWidth - paddleDims.width) * 0.5f;
    const float startY = kGameWindowHeight - kBoundaryThickness - paddleDims.height - 8.0f;

    Entity player("Vaus",
                  startX,
                  startY,
                  paddleDims.width,
                  paddleDims.height,
                  0.0f,
                  0.0f,
                  0.0f,
                  0.0f,
                  true,
                  true,
                  false,
                  true,
                  true,
                  paddleTexture,
                  1,
                  1,
                  10,
                  1.0f,
                  false,
                  [](Entity&){});
    player.setComponent("role", std::string("player"));
    player.setComponent("moveable", true);
    player.setComponent("anim_idle_texture_ptr",
        static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(paddleTexture)));
    player.setComponent("anim_move_texture_ptr",
        static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(paddleTexture)));
    player.setComponent("anim_attack_texture_ptr",
        static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(paddleTexture)));
    player.setComponent("anim_idle_cols", 1);
    player.setComponent("anim_idle_rows", 1);
    player.setComponent("anim_idle_delay", 8);
    player.setComponent("anim_move_cols", 1);
    player.setComponent("anim_move_rows", 1);
    player.setComponent("anim_move_delay", 8);
    player.setComponent("anim_attack_cols", 1);
    player.setComponent("anim_attack_rows", 1);
    player.setComponent("anim_attack_delay", 6);
    player.setComponent("anim_state", 0);
    applyAnimationConfig(player, "anim_idle");
    player.setisAffectedByGravity(false);
    player.setComponent("arkanoid_paddle", true);
    return simulation.addEntity(player);
}

void populateEnvironmentEntities(Simulation& simulation,
                                 const SceneAssets& assets,
                                 bool /*withBehavior*/)
{
    addBoardBackdrop(simulation, assets);
    addBoundaries(simulation, assets);
    addBrickRows(simulation, assets);
    addDecorations(simulation, assets);
}

} // namespace

Entity* populateClientScene(Simulation& simulation, SDL_Renderer* renderer)
{
    SceneAssets assets;
    assets.vausSpaceCraft = loadTexture(renderer, kTexturePathVaus);
    assets.vausSpaceCraftLarge = loadTexture(renderer, kTexturePathVausLarge);
    assets.energyBall = loadTexture(renderer, kTexturePathEnergyBall);
    assets.blueWall = loadTexture(renderer, kTexturePathBlueWall);
    assets.greenWall = loadTexture(renderer, kTexturePathGreenWall);
    assets.orangeWall = loadTexture(renderer, kTexturePathOrangeWall);
    assets.redWall = loadTexture(renderer, kTexturePathRedWall);
    assets.yellowWall = loadTexture(renderer, kTexturePathYellowWall);
    assets.pinkWall = loadTexture(renderer, kTexturePathPinkWall);
    assets.whiteWall = loadTexture(renderer, kTexturePathWhiteWall);
    assets.lightBlueWall = loadTexture(renderer, kTexturePathLightBlueWall);
    assets.goldWall = loadTexture(renderer, kTexturePathGoldWall);
    assets.silverWall = loadTexture(renderer, kTexturePathSilverWall);

    populateEnvironmentEntities(simulation, assets, false);
    return createPlayerEntity(simulation, assets);
}

void populateServerEnvironment(Simulation& simulation)
{
    SceneAssets assets;
    populateEnvironmentEntities(simulation, assets, true);
}

Entity* spawnServerPlayer(Simulation& simulation, PlayerId preferred)
{
    Dimensions dims = imageDimensionsFromFile(kTexturePathVausLarge,
                                              kPaddleWidthFallback,
                                              kPaddleHeightFallback);
    const float startX = (kGameWindowWidth - dims.width) * 0.5f;
    const float startY = kGameWindowHeight - kBoundaryThickness - dims.height - 8.0f;

    std::string name = "Player_" + std::to_string(preferred.value == 0 ? 0 : preferred.value);
    Entity player(name,
                  startX,
                  startY,
                  dims.width,
                  dims.height,
                  0.0f,
                  0.0f,
                  0.0f,
                  0.0f,
                  true,
                  true,
                  false,
                  true,
                  true,
                  nullptr,
                  1,
                  1,
                  10,
                  1.0f,
                  false,
                  [](Entity&){});
    player.setComponent("role", std::string("server_player"));
    player.setComponent("moveable", true);
    player.setisAffectedByGravity(false);

    Entity* added = simulation.addEntity(player);
    if (added)
    {
        simulation.registerPlayer(added, preferred);
    }
    return added;
}

Entity* spawnClientRemotePlayer(Simulation& simulation, SDL_Renderer* renderer, PlayerId id)
{
    static SDL_Texture* remoteTexture = nullptr;
    if (renderer && !remoteTexture)
    {
        remoteTexture = loadTexture(renderer, kTexturePathVausLarge);
        if (!remoteTexture)
        {
            remoteTexture = loadTexture(renderer, kTexturePathVaus);
        }
    }

    Dimensions dims = textureDimensions(remoteTexture,
                                        kPaddleWidthFallback,
                                        kPaddleHeightFallback);
    std::string name = "RemotePlayer_" + std::to_string(id.value);
    Entity remote(name,
                  0.0f,
                  0.0f,
                  dims.width,
                  dims.height,
                  0.0f,
                  0.0f,
                  0.0f,
                  0.0f,
                  true,
                  false,
                  false,
                  true,
                  true,
                  remoteTexture,
                  1,
                  1,
                  10,
                  1.0f,
                  false,
                  [](Entity&){});
    remote.setComponent("role", std::string("remote_player"));
    remote.setComponent("anim_idle_texture_ptr",
        static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(remoteTexture)));
    remote.setComponent("anim_move_texture_ptr",
        static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(remoteTexture)));
    remote.setComponent("anim_attack_texture_ptr",
        static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(remoteTexture)));
    remote.setComponent("anim_idle_cols", 1);
    remote.setComponent("anim_idle_rows", 1);
    remote.setComponent("anim_idle_delay", 8);
    remote.setComponent("anim_move_cols", 1);
    remote.setComponent("anim_move_rows", 1);
    remote.setComponent("anim_move_delay", 8);
    remote.setComponent("anim_attack_cols", 1);
    remote.setComponent("anim_attack_rows", 1);
    remote.setComponent("anim_attack_delay", 6);
    remote.setComponent("anim_state", 0);

    Entity* entity = simulation.addEntity(remote);
    if (entity)
    {
        entity->setControllable(false);
        entity->setMovable(true);
        entity->setisAffectedByGravity(false);
        entity->isCollidable(false);
        applyAnimationConfig(*entity, "anim_idle");
    }
    return entity;
}

} // namespace scene
