#include "scene_factory.h"

#include <SDL3_image/SDL_image.h>
#include <initializer_list>
#include <string>

namespace scene
{
namespace
{
constexpr int kGameWindowWidth = 1200, kGameWindowHeight = 800;
constexpr float kFrontStonesHeightFallback = 120.0f, kMovingPlatformWidthFallback = 512.0f,
                kMovingPlatformHeightFallback = 64.0f, kAspidSheetWidthFallback = 576.0f,
                kAspidSheetHeightFallback = 96.0f, kAlubaSheetWidthFallback = 512.0f,
                kAlubaSheetHeightFallback = 384.0f, kNyxSheetWidthFallback = 512.0f,
                kNyxSheetHeightFallback = 256.0f, kPlayerSheetWidthFallback = 320.0f,
                kPlayerSheetHeightFallback = 180.0f, kCoinSheetWidthFallback = 256.0f,
                kCoinSheetHeightFallback = 256.0f, kCheckpointSheetWidthFallback = 139.0f,
                kCheckpointSheetHeightFallback = 107.0f, kCheckpoint2SheetWidthFallback = 76.0f,
                kCheckpoint2SheetHeightFallback = 262.0f, kDeathSheetWidthFallback = 6660.0f,
                kDeathSheetHeightFallback = 217.0f, kMossyStonesWidthFallback = 96.0f,
                kMossyStonesHeightFallback = 32.0f, kCloudWidthFallback = 512.0f,
                kCloudHeightFallback = 128.0f;

constexpr float kAspidColumns = 6.0f, kAspidRows = 1.0f, kAlubaColumns = 4.0f,
                kAlubaRows = 3.0f, kNyxColumns = 8.0f, kNyxRows = 1.0f,
                kPlayerColumns = 4.0f, kPlayerRows = 1.0f,
                kCoinColumns = 1.0f, kCoinRows = 1.0f,
                kDeathColumns = 12.f, kDeathRows = 1.0f,
                kCloudColumns = 2.0f, kCloudRows = 1.0f;

struct Dimensions
{
    float width;
    float height;
};

struct SceneAssets
{
    SDL_Texture* platform = nullptr;
    SDL_Texture* droneAspid = nullptr;
    SDL_Texture* droneAluba = nullptr;
    SDL_Texture* movingPlatform = nullptr;
    SDL_Texture* movingPlatform1 = nullptr;
    SDL_Texture* movingPlatform2 = nullptr;
    SDL_Texture* staticLedge = nullptr;
    SDL_Texture* mossyStones = nullptr;
    SDL_Texture* nyx = nullptr;
    SDL_Texture* checkpoint = nullptr;
    SDL_Texture* checkpoint2 = nullptr;
    SDL_Texture* deathZone = nullptr;
    SDL_Texture* player = nullptr;
    SDL_Texture* coin = nullptr;
    SDL_Texture* money = nullptr;
    SDL_Texture* cloud = nullptr;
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

Dimensions spriteFrameDimensions(SDL_Texture* texture, const char* path,
                                 float sheetFallbackWidth, float sheetFallbackHeight,
                                 float columns, float rows)
{
    const Dimensions sheet = texture ? textureDimensions(texture, sheetFallbackWidth, sheetFallbackHeight)
                                     : imageDimensionsFromFile(path, sheetFallbackWidth, sheetFallbackHeight);
    return {sheet.width / (columns <= 0.0f ? 1.0f : columns),
            sheet.height / (rows <= 0.0f ? 1.0f : rows)};
}

void populateEnvironmentEntities(Simulation& simulation, const SceneAssets& assets, bool withBehavior, bool includeNyx)
{
    const auto fallbackDims = [](SDL_Texture* tex, const char* path, float w, float h) {
        return tex ? textureDimensions(tex, w, h) : imageDimensionsFromFile(path, w, h);
    };
    const Dimensions platformDims = fallbackDims(assets.platform, "media/front_stones.png",
                                                 static_cast<float>(kGameWindowWidth) * 2.0f,
                                                 kFrontStonesHeightFallback);
    const float platformHeight = platformDims.height;
    Entity platform("Platform", -20.0f, static_cast<float>(kGameWindowHeight) - platformHeight,
                    static_cast<float>(kGameWindowWidth) * 2.0f, platformHeight, assets.platform,
                    1, 1, 0, false, false, true, [](Entity&){});
    simulation.addEntity(platform);

    const Dimensions aspidFrame = spriteFrameDimensions(assets.droneAspid, "media/aspid_crop.png",
                                                        kAspidSheetWidthFallback, kAspidSheetHeightFallback,
                                                        kAspidColumns, kAspidRows);
    Entity aspid("Aspid", 30.0f, 30.0f, aspidFrame.width, aspidFrame.height,
                 0, 0, 0, 0, true, false, true, false, true, assets.droneAspid,
                 static_cast<int>(kAspidColumns), static_cast<int>(kAspidRows), 6, 0.6f,
                 false, [](Entity&){});
    if (withBehavior) aspid.setPathVectors({{25.0f, 0.0f, 1000}, {0.0f, 40.0f, 500}, {25.0f, -25.0f, 700}});
    simulation.addEntity(aspid);

    const Dimensions alubaFrame = spriteFrameDimensions(assets.droneAluba, "media/aluba_crop.png",
                                                        kAlubaSheetWidthFallback, kAlubaSheetHeightFallback,
                                                        kAlubaColumns, kAlubaRows);
    Entity aluba("Aluba", 700.0f, 50.0f, alubaFrame.width, alubaFrame.height,
                 0, 0, 0, 0, true, false, true, false, true, assets.droneAluba,
                 static_cast<int>(kAlubaColumns), static_cast<int>(kAlubaRows), 10, 0.3f,
                 false, [](Entity&){});
    if (withBehavior) aluba.setPathVectors({{-20.0f, 0.0f, 1000}, {0.0f, 40.0f, 1000}, {25.0f, -25.0f, 700}});
    simulation.addEntity(aluba);

    const auto spawnMoving = [&](const char* name, float x, float y, SDL_Texture* tex,
                                 const std::initializer_list<Entity::PathVector>& paths) {
        const Dimensions dims = fallbackDims(tex, "media/floor.png",
                                             kMovingPlatformWidthFallback, kMovingPlatformHeightFallback);
        Entity e(name, x, y, dims.width, dims.height,
                 0, 0, 0, 0, true, false, false, true, true, tex,
                 1, 0, 0, 0.75f, false, [](Entity&){});
        if (withBehavior) e.setPathVectors(paths);
        simulation.addEntity(e);
    };
    spawnMoving("movingPlatform", 10.0f, 550.0f, assets.movingPlatform,
                {{25.0f, 0.0f, 2000}, {-25.0f, 0.0f, 2000}});
    spawnMoving("movingPlatform1", static_cast<float>(kGameWindowWidth) / 3.0f, 375.0f,
                assets.movingPlatform1, {{25.0f, 0.0f, 1000}, {-25.0f, 0.0f, 1000}});
    spawnMoving("movingPlatform2", static_cast<float>(kGameWindowWidth - 10), 640.0f,
                assets.movingPlatform2, {{-25.0f, 0.0f, 2000}, {25.0f, 0.0f, 2000}});
    spawnMoving("movingPlatformVertical", 1200.0f, 600.0f, assets.movingPlatform,
                {{0.0f, -25.0f, 900}, {0.0f, 25.0f, 900}});

    const Dimensions ledgeDims = fallbackDims(assets.staticLedge, "media/floor.png",
                                              kMovingPlatformWidthFallback, kMovingPlatformHeightFallback);
    Entity staticLedge("StaticLedge", 425.0f, 485.0f, ledgeDims.width, ledgeDims.height,
                       assets.staticLedge, 1, 1, 0, false, false, true, [](Entity&){});
    staticLedge.setScale(0.75f);
    simulation.addEntity(staticLedge);

    Entity staticLedge2("StaticLedge", 950.0f, 280.0f, ledgeDims.width, ledgeDims.height,
        assets.staticLedge, 1, 1, 0, false, false, true, [](Entity&){});
    staticLedge2.setScale(0.75f);
    simulation.addEntity(staticLedge2);  

    Entity staticLedge3("StaticLedge", 1400.0f, 280.0f, ledgeDims.width, ledgeDims.height,
        assets.staticLedge, 1, 1, 0, false, false, true, [](Entity&){});
    staticLedge3.setScale(0.75f);
    simulation.addEntity(staticLedge3);

    const Dimensions ledgeDims1 = fallbackDims(assets.mossyStones, "media/mossy_stones.png",
        kMossyStonesWidthFallback, kMossyStonesHeightFallback);

    Entity staticLedgeA("StaticLedgeA", 1750.0f, 600.0f, ledgeDims1.width * 1.85f, ledgeDims1.height + 1.25f,
    assets.mossyStones, 1, 1, 0, false, false, true, [](Entity&){});
    staticLedge.setScale(1.50f);
    simulation.addEntity(staticLedgeA);

    Entity staticLedgeB("StaticLedgeB", 1975.0f, 500.0f, ledgeDims1.width * 1.85f, ledgeDims1.height * 1.25f,
    assets.mossyStones, 1, 1, 0, false, false, true, [](Entity&){});
    staticLedge2.setScale(1.50f);
    simulation.addEntity(staticLedgeB);  

    Entity staticLedgeC("StaticLedgeC", 2200.0f, 620.0f, ledgeDims1.width * 1.85f, ledgeDims1.height * 1.25f,
    assets.mossyStones, 1, 1, 0, false, false, true, [](Entity&){});
    staticLedge3.setScale(1.50f);
    simulation.addEntity(staticLedgeC);

    const Dimensions cloudFrame = spriteFrameDimensions(assets.cloud, "media/cloud.png",
                                                        kCloudWidthFallback, kCloudHeightFallback,
                                                        kCloudColumns, kCloudRows);
    Entity cloud("Cloud", 2200.0f, 220.0f, cloudFrame.width, cloudFrame.height,
                 0.0f, 0.0f, 0.0f, 0.0f,
                 true, false, false, false, false,
                 assets.cloud, static_cast<int>(kCloudColumns), static_cast<int>(kCloudRows),
                 12, 1.0f, false, [](Entity&){});
    if (withBehavior) {
        cloud.setPathVectors({ {-35.0f, 0.0f, 900}, {35.0f, 0.0f, 900}, });
    }
    simulation.addEntity(cloud);

    const float nyxScale = 1.0f;
    auto nyxLogic = [](Entity& self) {
        self.setDisabled(true);
        self.isCollidable(false);
        SDL_Log("Nyx has been killed!");
    };
    const Dimensions nyxFrame = spriteFrameDimensions(assets.nyx, "media/darkworld_enemy_nyx_awake.png",
                                                      kNyxSheetWidthFallback, kNyxSheetHeightFallback,
                                                      kNyxColumns, kNyxRows);
    const float nyxX = platform.getX() + 1600.0f;
    const float nyxY = platform.getY() - nyxFrame.height * nyxScale - 8.0f;
    Entity nyx(
        "NyxAwake", nyxX, nyxY, nyxFrame.width, nyxFrame.height, 0.0f, 0.0f, 0.0f, 0.0f,
        false, false, false, false, true,
        assets.nyx, static_cast<int>(kNyxColumns), static_cast<int>(kNyxRows),
        8, nyxScale, false, [](Entity& e) { e.setDisabled(true); e.setScale(0.0f); e.setHeight(0.0f);
            e.setWidth(0.0f); SDL_Log("%s has been killed!", e.getName().c_str()); });
    nyx.setScale(nyxScale);
    nyx.isCollidable(true);
    simulation.addEntity(nyx);

    const Dimensions deathFrame = spriteFrameDimensions(assets.deathZone, "media/centipedeDeathZone.png",
                                                        kDeathSheetWidthFallback, kDeathSheetHeightFallback,
                                                        kDeathColumns, kDeathRows);
    constexpr float deathScale = 0.35f;
    const float deathX = staticLedge3.getX();
    const float deathY = staticLedge3.getY() - deathFrame.height * 0.25f;
    Entity death(
        "DeathZone", deathX, deathY, deathFrame.width, deathFrame.height * 0.75f,
        0.0f, 0.0f, 0.0f, 0.0f, false, false, true, false, true,
        assets.deathZone, static_cast<int>(kDeathColumns), static_cast<int>(kDeathRows),
        12, deathScale, false, [](Entity& e) {
            SDL_Log("%s triggered!", e.getName().c_str());
        });
    death.isCollidable(true);
    simulation.addEntity(death);

    Entity death2(
        "DeathZone2", staticLedgeC.getX(), staticLedgeC.getY() - deathFrame.height * 0.25f, deathFrame.width, deathFrame.height * 0.75f,
        0.0f, 0.0f, 0.0f, 0.0f, false, false, true, false, true,
        assets.deathZone, static_cast<int>(kDeathColumns), static_cast<int>(kDeathRows),
        12, deathScale, false, [](Entity& e) {
            SDL_Log("%s triggered!", e.getName().c_str());
        });
    death.isCollidable(true);
    simulation.addEntity(death2);

    const Dimensions checkpointFrame = spriteFrameDimensions(assets.checkpoint, "media/checkpoint.png",
                                                             kCheckpointSheetWidthFallback,
                                                             kCheckpointSheetHeightFallback,
                                                             1.0f, 1.0f);
    constexpr float checkpointScale = 0.85f;
    const float checkpointX = platform.getX() + 200.0f;
    const float checkpointY = platform.getY() - checkpointFrame.height * checkpointScale;
    Entity checkpoint(
        "Checkpoint", checkpointX, checkpointY, checkpointFrame.width, checkpointFrame.height,
        0.0f, 0.0f, 0.0f, 0.0f, false, false, false, false, true, assets.checkpoint,
        1, 1, 0, checkpointScale, false, [](Entity&){});
    checkpoint.isCollidable(false);
    checkpoint.setComponent("checkpoint", true);
    simulation.addEntity(checkpoint);
    
    const Dimensions checkpoint2Frame = spriteFrameDimensions(assets.checkpoint2, "media/checkpoint2.png",
                                                              kCheckpoint2SheetWidthFallback,
                                                              kCheckpoint2SheetHeightFallback,
                                                              1.0f, 1.0f);
    const float checkpoint2X = staticLedge2.getX() + 100.0f;
    constexpr float checkpoint2Scale = 0.85f;
    const float checkpoint2Y = staticLedge2.getY() - checkpoint2Frame.height * checkpoint2Scale;
    Entity checkpoint2(
        "Checkpoint2", checkpoint2X, checkpoint2Y, checkpoint2Frame.width, checkpoint2Frame.height,
        0.0f, 0.0f, 0.0f, 0.0f, false, false, false, false, true, assets.checkpoint2,
        1, 1, 0, checkpoint2Scale, false, [](Entity&){});
    checkpoint2.isCollidable(false);
    checkpoint2.setComponent("checkpoint", true);
    simulation.addEntity(checkpoint2);

    const Dimensions coinFrame = spriteFrameDimensions(assets.coin, "media/dream_gate_inv_icon.png",
                                                       kCoinSheetWidthFallback, kCoinSheetHeightFallback,
                                                       kCoinColumns, kCoinRows);
    constexpr float coinScale = 0.35f;
    const auto makeCoin = [&](const char* name, float x, float baseY) {
        Entity coin(name, x, baseY - coinFrame.height * coinScale, coinFrame.width, coinFrame.height,
                    0.0f, 0.0f, 0.0f, 0.0f, false, false, false, false, true, assets.coin,
                    static_cast<int>(kCoinColumns), static_cast<int>(kCoinRows), 0, 1.0f, false,
                    [](Entity& e) { e.setDisabled(true); e.setScale(0.0f); e.setHeight(0.0f);
                                    e.setWidth(0.0f); SDL_Log("%s collected!", e.getName().c_str()); });
        coin.setScale(coinScale); return coin;
    };
    simulation.addEntity(makeCoin("FirstCoin", 650.0f, platform.getY()));
    simulation.addEntity(makeCoin("SecondCoin", 920.0f, platform.getY()));

    
    auto coinImageDims = imageDimensionsFromFile("media/coin.png", 32.0f, 32.0f);
    auto coinTexDims = assets.money ? textureDimensions(assets.money, coinImageDims.width, coinImageDims.height)
                                   : coinImageDims;
    const float coinFrameCols = 10.0f;
    const float coinFrameW = coinTexDims.width / coinFrameCols;
    const float coinFrameH = coinTexDims.height;

    auto makeMoney = [&](float x, float y) {
        Entity money(
            "Money", x, y,
            coinFrameW, coinFrameH,
            0.0f, 0.0f, 0.0f, 0.0f,
            true, false,
            false, false, true,
            assets.money,
            10, 1, 10,
            0.2f, true,
            [](Entity& self){ self.isCollidable(false); self.setDisabled(true); }
        );
        money.setComponent("collectible", true);
        money.setComponent("value", static_cast<std::uint32_t>(1));
        return money;
    };

    simulation.addEntity(makeMoney(staticLedge.getX() + 60.0f, staticLedge.getY() - coinFrameH));
    simulation.addEntity(makeMoney(1400.0f, 600.0f));
    simulation.addEntity(makeMoney(staticLedge2.getX() + 60.0f, staticLedge2.getY() - coinFrameH));
}

Entity* createPlayerEntity(Simulation& simulation, const SceneAssets& assets)
{
    const Dimensions frame = spriteFrameDimensions(assets.player, "media/darkworld_character_cainhurst_right.png",
                                                   kPlayerSheetWidthFallback, kPlayerSheetHeightFallback,
                                                   kPlayerColumns, kPlayerRows);
    Entity playerEntity("Player", static_cast<float>(2 * kGameWindowWidth / 3),
                        static_cast<float>(kGameWindowHeight / 3), frame.width, frame.height,
                        0, 0, 0, 0, true, true, false, false, true, assets.player,
                        static_cast<int>(kPlayerColumns), static_cast<int>(kPlayerRows),
                        20, 1.5f, true, [](Entity&){});
    if (Entity* player = simulation.addEntity(playerEntity))
    {
        simulation.setCheckpointSpawn(player->getX(), player->getY());
        return player;
    }
    return nullptr;
}

}

Entity* populateClientScene(Simulation& simulation, SDL_Renderer* renderer)
{
    const SceneAssets assets{
        loadTexture(renderer, "media/front_stones.png"),
        loadTexture(renderer, "media/aspid_crop.png"),
        loadTexture(renderer, "media/aluba_crop.png"),
        loadTexture(renderer, "media/floor.png"),
        loadTexture(renderer, "media/floor.png"),
        loadTexture(renderer, "media/floor.png"),
        loadTexture(renderer, "media/floor.png"),
        loadTexture(renderer, "media/mossy_stones.png"),
        loadTexture(renderer, "media/darkworld_enemy_nyx_awake.png"),
        loadTexture(renderer, "media/checkpoint.png"),
        loadTexture(renderer, "media/checkpoint2.png"),
        loadTexture(renderer, "media/centipedeDeathZone.png"),
        loadTexture(renderer, "media/darkworld_character_cainhurst_right.png"),
        loadTexture(renderer, "media/dream_gate_inv_icon.png"),
        loadTexture(renderer, "media/coin.png"),
        loadTexture(renderer, "media/cloud.png")};
        

    populateEnvironmentEntities(simulation, assets, false, false);
    return createPlayerEntity(simulation, assets);
}

void populateServerEnvironment(Simulation& simulation)
{
    SceneAssets serverAssets;
    populateEnvironmentEntities(simulation, serverAssets, true, true);
}

Entity* spawnServerPlayer(Simulation& simulation, PlayerId preferred)
{
    const Dimensions frame = spriteFrameDimensions(nullptr, "media/darkworld_character_cainhurst_right.png",
                                                  kPlayerSheetWidthFallback, kPlayerSheetHeightFallback,
                                                  kPlayerColumns, kPlayerRows);
    Entity* added = simulation.addEntity(Entity("Player_" + std::to_string(preferred.value == 0 ? 0 : preferred.value),
                                               static_cast<float>(2 * kGameWindowWidth / 3),
                                               static_cast<float>(kGameWindowHeight / 3), frame.width, frame.height,
                                               0, 0, 0, 0, true, true, false, false, true, nullptr,
                                               static_cast<int>(kPlayerColumns), static_cast<int>(kPlayerRows),
                                               20, 1.5f, true, [](Entity&){}));
    if (added)
    {
        simulation.registerPlayer(added, preferred);
    }
    return added;
}

Entity* spawnClientRemotePlayer(Simulation& simulation, SDL_Renderer* renderer, PlayerId id)
{
    static SDL_Texture* remoteTexture = nullptr;
    if (!remoteTexture && renderer) remoteTexture = loadTexture(renderer, "media/darkworld_character_cainhurst_right.png");

    const Dimensions frame = spriteFrameDimensions(remoteTexture, "media/darkworld_character_cainhurst_right.png",
                                                  kPlayerSheetWidthFallback, kPlayerSheetHeightFallback,
                                                  kPlayerColumns, kPlayerRows);
    Entity* entity = simulation.addEntity(Entity("RemotePlayer_" + std::to_string(id.value), 0.0f, 0.0f,
                                                frame.width, frame.height, 0, 0, 0, 0, true, false, false,
                                                false, true, remoteTexture,
                                                static_cast<int>(kPlayerColumns), static_cast<int>(kPlayerRows),
                                                20, 1.5f, false, [](Entity&){}));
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
