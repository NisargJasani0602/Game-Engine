// ============================================================================
//  Pac-Man Scene Factory — Final Unified Version (Compatible + ASCII Map)
// ============================================================================

#include "scene_factory.h"

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "../engine/animation_config.h"
#include "../engine/events.h"
#include "../engine/memory/CoinPool.h"

namespace scene
{
namespace
{

// ============================================================================
// CONSTANTS
// ============================================================================
constexpr float kGameWidth  = 1200.0f;
constexpr float kGameHeight = 800.0f;

// tile/grid settings
constexpr float kCellSize   = 55.0f;
constexpr float kWallSize   = 55.0f;

// Player settings
constexpr float kPlayerSpeed = 220.0f;
constexpr float kPlayerScale = 0.75f;

// Ghost
constexpr float kGhostSpeed = 140.0f;
constexpr float kGhostScale = 0.8f;

// Fallback sizes
constexpr float kPlayerFallbackW = 80.0f;
constexpr float kPlayerFallbackH = 180.0f;

constexpr float kGhostFallbackW = 36.0f;
constexpr float kGhostFallbackH = 36.0f;

// ============================================================================
// PAC-MAN MAP (ASCII)
// ============================================================================
static const char* MAP[] =
{
    "#########################",
    "#.........###.........###",
    "#.###.###.###.###.###.###",
    "#.###.###.###.###.###.###",
    "#.......................#",
    "#####.###.#######.###.###",
    "#####.###...#...#.###.###",
    "#.....#####.#.#.#####...#",
    "#.###.#...........#.###.#",
    "#.###.#.#########.#.###.#",
    "#.....#.....#.....#.....#",
    "#####.#####.#.#####.#####",
    "#.........#...#.........#",
    "#.###.###.#####.###.###.#",
    "#.###.###.......###.###.#",
    "#.......................#",
    "#########################"
};

constexpr int MAP_H = 17;
constexpr int MAP_W = 25;

// Pooled coins (uses custom allocator).
static CoinPool gCoinPool(sizeof(Entity), 64);


// ============================================================================
// Texture Helpers
// ============================================================================
SDL_Texture* makeColoredTexture(SDL_Renderer* renderer, SDL_Color c, float w, float h)
{
    SDL_Surface* surf = SDL_CreateSurface((int)w, (int)h, SDL_PIXELFORMAT_RGBA8888);
    Uint32 px = SDL_MapSurfaceRGBA(surf, c.r, c.g, c.b, c.a);
    SDL_FillSurfaceRect(surf, nullptr, px);
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surf);
    SDL_DestroySurface(surf);
    return tex;
}

SDL_Texture* loadTexture(SDL_Renderer* renderer, const char* path)
{
    SDL_Texture* t = IMG_LoadTexture(renderer, path);
    if (!t) SDL_Log("Failed to load %s", path);
    return t;
}

struct Dimensions { float w; float h; };

Dimensions dimsFromTexture(SDL_Texture* t, float fw, float fh)
{
    if (!t) return {fw, fh};
    float tw = 0, th = 0;
    SDL_GetTextureSize(t, &tw, &th);
    return {tw, th};
}

Dimensions imageDimensionsFromFile(const char* path, float fallbackW, float fallbackH)
{
    SDL_Surface* surf = IMG_Load(path);
    if (!surf) return {fallbackW, fallbackH};
    Dimensions d{static_cast<float>(surf->w), static_cast<float>(surf->h)};
    SDL_DestroySurface(surf);
    return d;
}


// ============================================================================
// Build Walls From ASCII Map
// ============================================================================
void buildPacmanWalls(Simulation& sim, SDL_Texture* wallTex)
{
    float originX = (kGameWidth  - MAP_W * kCellSize) * 0.5f;
    float originY = (kGameHeight - MAP_H * kCellSize) * 0.5f;

    for (int r = 0; r < MAP_H; ++r)
    {
        for (int c = 0; c < MAP_W; ++c)
        {
            if (MAP[r][c] == '#')
            {
                float x = originX + c * kCellSize;
                float y = originY + r * kCellSize;

                Entity wall(
                    "Wall",
                    x, y,
                    kWallSize, kWallSize,
                    wallTex,
                    1, 1, 0,
                    false, false,
                    true,  // platform
                    [](Entity&) {}
                );

                wall.isCollidable(true);
                wall.setComponent("disable_parallax_background", true);

                sim.addEntity(wall);
            }
        }
    }
}


// ============================================================================
// Player
// ============================================================================
Entity* createPacmanPlayer(Simulation& sim,
                           SDL_Texture* idle,
                           SDL_Texture* move,
                           SDL_Texture* atk)
{
    Dimensions d = dimsFromTexture(move, kPlayerFallbackW * 4.0f, kPlayerFallbackH);

    float frameW = d.w / 4.0f;
    float frameH = d.h;

    int spawnRow = 1;  // top-left safe corridor
    int spawnCol = 1;
    
    float originX = (kGameWidth  - MAP_W * kCellSize) * 0.5f;
    float originY = (kGameHeight - MAP_H * kCellSize) * 0.5f;
    
    float px = originX + spawnCol * kCellSize;
    float py = originY + spawnRow * kCellSize;

    Entity p(
        "PacmanPlayer",
        px, py,
        frameW, frameH,
        0, 0,
        0, 0,
        true,  // movable
        true,  // controllable
        false, // enemy
        false, // isPlatform
        true,  // collidable
        move,
        4, 1,
        12,
        kPlayerScale,
        false,
        [](Entity&) {}
    );

    p.setComponent("role", std::string("player"));
    p.setComponent("moveable", true);
    p.setComponent("disable_parallax_background", true);
    p.setComponent("pacman_player", true);

    // Animation setup
    p.setComponent("anim_idle_texture_ptr",   (uint64_t)idle);
    p.setComponent("anim_move_texture_ptr",   (uint64_t)move);
    p.setComponent("anim_attack_texture_ptr", (uint64_t)atk);

    p.setComponent("anim_idle_cols", 1);
    p.setComponent("anim_idle_rows", 1);
    p.setComponent("anim_idle_delay", 8);

    p.setComponent("anim_move_cols", 4);
    p.setComponent("anim_move_rows", 1);
    p.setComponent("anim_move_delay", 12);

    p.setComponent("anim_attack_cols", 4);
    p.setComponent("anim_attack_rows", 1);
    p.setComponent("anim_attack_delay", 5);

    p.setComponent("anim_state", 0);
    applyAnimationConfig(p, "anim_idle");

    return sim.addEntity(p);
}

// ============================================================================
// Coins (Collectibles)
// ============================================================================

void spawnCoins(Simulation& sim, SDL_Texture* coinTex)
{
    if (!coinTex) return;

    // Coin texture dimensions (fallback to file dimensions if needed)
    auto coinImageDims = imageDimensionsFromFile("media/coin.png", 32.0f, 32.0f);
    Dimensions coinDims = dimsFromTexture(coinTex, coinImageDims.w, coinImageDims.h);

    const float coinFrameCols = 10.0f;
    const float frameW = coinDims.w / coinFrameCols;
    const float frameH = coinDims.h;

    auto makeCoin = [&](float x, float y) {
        int poolId = -1;
        Entity* pooled = gCoinPool.spawn(x, y, frameW, frameH, coinTex, poolId);
        if (!pooled)
        {
            SDL_Log("CoinPool: failed to spawn coin (pool full?)");
            return;
        }
        // Copy into world; release pool slot immediately.
        sim.addEntity(*pooled);
        gCoinPool.destroy(poolId, pooled);
    };

    // ----- Random placement on walkable tiles -----

    float originX = (kGameWidth  - MAP_W * kCellSize) * 0.25f;
    float originY = (kGameHeight - MAP_H * kCellSize) * 0.25f;

    // Choose ~15 random coins
    const int NUM_COINS = 15;

    for (int i = 0; i < NUM_COINS; i++)
    {
        int r, c;

        // Find a walkable '.' cell
        do {
            r = rand() % MAP_H;
            c = rand() % MAP_W;
        }
        while (MAP[r][c] != '.');  // must be path space

        float x = originX + c * kCellSize + (kCellSize - frameW)*0.25f;
        float y = originY + r * kCellSize + (kCellSize - frameH)*0.25f;

        makeCoin(x, y);
    }
}

// ============================================================================
// Skullduggery enemies (1 row, 6 cols sprite)
// ============================================================================
void spawnSkullduggers(Simulation& sim, SDL_Texture* skullTex)
{
    if (!skullTex) return;

    Dimensions dims = dimsFromTexture(skullTex, 384.0f, 64.0f);
    const float frameW = dims.w / 6.0f;
    const float frameH = dims.h;

    float originX = (kGameWidth  - MAP_W * kCellSize) * 0.5f;
    float originY = (kGameHeight - MAP_H * kCellSize) * 0.5f;

    std::vector<std::pair<int,int>> walkable;
    for (int r = 0; r < MAP_H; ++r)
    {
        for (int c = 0; c < MAP_W; ++c)
        {
            if (MAP[r][c] == '.')
                walkable.push_back({r, c});
        }
    }

    if (walkable.empty()) return;

    std::mt19937 rng(std::random_device{}());
    std::shuffle(walkable.begin(), walkable.end(), rng);

    const int spawnCount = std::min(4, static_cast<int>(walkable.size()));
    for (int i = 0; i < spawnCount; ++i)
    {
        auto [r, c] = walkable[i];

        float x = originX + c * kCellSize + (kCellSize - frameW) * 0.5f;
        float y = originY + r * kCellSize + (kCellSize - frameH) * 0.5f;

        Entity skull(
            "Skullduggery",
            x, y,
            frameW, frameH,
            0, 0, 0, 0,
            true,   // movable
            false,  // not controllable
            true,   // enemy
            false,  // not a platform
            true,   // collidable
            skullTex,
            6, 1,
            10,
            1.0f,
            false,
            [](Entity&) {}
        );

        skull.setComponent("enemy", true);
        skull.setComponent("disable_parallax_background", true);

        sim.addEntity(skull);
    }
}

// ============================================================================
// Ghost patrols (happy/sad) using path vectors
// ============================================================================
void spawnGhostPatrols(Simulation& sim, SDL_Texture* happyTex, SDL_Texture* sadTex)
{
    // Collect open tiles away from walls so sprites don't overlap bricks.
    std::vector<std::pair<int,int>> walkable;
    for (int r = 0; r < MAP_H; ++r)
    {
        for (int c = 0; c < MAP_W; ++c)
        {
            if (MAP[r][c] != '.') continue;
            bool nearWall =
                (r > 0 && MAP[r-1][c] == '#') ||
                (r < MAP_H-1 && MAP[r+1][c] == '#') ||
                (c > 0 && MAP[r][c-1] == '#') ||
                (c < MAP_W-1 && MAP[r][c+1] == '#');
            if (!nearWall) walkable.push_back({r, c});
        }
    }
    if (walkable.empty()) return;

    std::mt19937 rng(std::random_device{}());
    std::shuffle(walkable.begin(), walkable.end(), rng);

    auto spawnGhost = [&](const char* name,
                          SDL_Texture* tex,
                          int mapRow,
                          int mapCol,
                          const std::vector<Entity::PathVector>& path)
    {
        if (!tex) return;

        Dimensions dims = dimsFromTexture(tex, 64.0f, 64.0f);
        float frameW = dims.w;
        float frameH = dims.h;
        const float scale = 0.18f; // keep ghosts inside corridors

        float originX = (kGameWidth  - MAP_W * kCellSize) * 0.5f;
        float originY = (kGameHeight - MAP_H * kCellSize) * 0.5f;

        float x = originX + mapCol * kCellSize + (kCellSize - frameW * scale) * 0.5f;
        float y = originY + mapRow * kCellSize + (kCellSize - frameH * scale) * 0.5f;

        Entity ghost(
            name,
            x, y,
            frameW, frameH,
            0, 0, 0, 0,
            true,   // movable
            false,  // not controllable
            true,   // enemy
            false,  // not platform
            true,   // collidable
            tex,
            1, 1,
            8,
            scale,
            false,
            [](Entity&) {}
        );

        ghost.setComponent("enemy", true);
        ghost.setComponent("disable_parallax_background", true);
        ghost.setComponent("client_simulated", true); // allow movement in replica mode
        ghost.setPathVectors(path);

        sim.addEntity(ghost);
    };

    // Predefined patrols: one horizontal, one vertical
    const std::vector<Entity::PathVector> horizPath = {
        { 70.0f, 0.0f, 550 },
        {-70.0f, 0.0f, 550 },
    };
    const std::vector<Entity::PathVector> vertPath = {
        { 0.0f, 70.0f, 450 },
        { 0.0f,-70.0f, 450 },
    };
    const std::vector<Entity::PathVector> diagPath = {
        { 60.0f, 40.0f, 400 },
        {-60.0f,-40.0f, 400 },
    };

    // Use distinct safe tiles from the shuffled list
    int happyR = walkable[0].first;
    int happyC = walkable[0].second;
    int sadR = walkable.size() > 1 ? walkable[1].first : happyR;
    int sadC = walkable.size() > 1 ? walkable[1].second: happyC;
    int happy2R = walkable.size() > 2 ? walkable[2].first : happyR;
    int happy2C = walkable.size() > 2 ? walkable[2].second: happyC;

    spawnGhost("GhostHappy", happyTex, happyR, happyC, horizPath);
    spawnGhost("GhostSad",   sadTex,   sadR,   sadC,   vertPath);
    spawnGhost("GhostHappy2", happyTex, happy2R, happy2C, diagPath);
}

// ============================================================================
// Flag (goal) — 1 row, 5 columns, bottom-right walkable tile
// ============================================================================
void spawnFlag(Simulation& sim, SDL_Texture* flagTex)
{
    if (!flagTex) return;

    Dimensions dims = dimsFromTexture(flagTex, 300.0f, 60.0f);
    const float frameW = dims.w / 5.0f;
    const float frameH = dims.h;

    // find bottom-right-most walkable tile
    int foundR = -1, foundC = -1;
    for (int r = MAP_H - 1; r >= 0 && foundR < 0; --r)
    {
        for (int c = MAP_W - 1; c >= 0; --c)
        {
            if (MAP[r][c] == '.')
            {
                foundR = r;
                foundC = c;
                break;
            }
        }
    }
    if (foundR < 0) return;

    float originX = (kGameWidth  - MAP_W * kCellSize) * 0.5f;
    float originY = (kGameHeight - MAP_H * kCellSize) * 0.5f;

    const float scale = 0.8f;
    float x = originX + foundC * kCellSize + (kCellSize - frameW * scale) * 0.5f;
    float y = originY + foundR * kCellSize + (kCellSize - frameH * scale) * 0.5f;

    Entity flag(
        "Flag",
        x, y,
        frameW, frameH,
        0, 0, 0, 0,
        false, // movable
        false, // controllable
        false, // enemy
        false, // platform
        true,  // collidable (for detection)
        flagTex,
        5, 1,
        12,
        scale,
        false,
        [](Entity&) {}
    );

    flag.setComponent("goal_flag", true);
    flag.setComponent("checkpoint", true); // ensure collision events fire
    flag.setComponent("disable_parallax_background", true);

    sim.addEntity(flag);
}


// ============================================================================
// Environment Setup
// ============================================================================
void setupEnvironment(Simulation& sim, SDL_Renderer* renderer, SDL_Texture*& wallTex)
{
    if (!wallTex)
        wallTex = makeColoredTexture(renderer, SDL_Color{160, 160, 160, 255}, kWallSize, kWallSize);

    buildPacmanWalls(sim, wallTex);
}

} // namespace


// ============================================================================
// Public API
// ============================================================================

Entity* populateClientScene(Simulation& sim, SDL_Renderer* renderer)
{
    // Use brick texture for walls; fallback to colored if load fails.
    SDL_Texture* wallTex = loadTexture(renderer, "media/brick.png");

    SDL_Texture* idle = loadTexture(renderer, "media/cainhurst_idle.png");
    SDL_Texture* move = loadTexture(renderer, "media/darkworld_character_cainhurst_right.png");
    SDL_Texture* atk  = loadTexture(renderer, "media/cainhurst_action.png");
    SDL_Texture* coin = loadTexture(renderer, "media/coin.png");
    SDL_Texture* skull = loadTexture(renderer, "media/skullduggery.png");
    SDL_Texture* ghostHappy = loadTexture(renderer, "media/ghost_happy.png");
    SDL_Texture* ghostSad   = loadTexture(renderer, "media/ghost_sad.png");
    SDL_Texture* flag = loadTexture(renderer, "media/flag.png");

    setupEnvironment(sim, renderer, wallTex);
    spawnCoins(sim, coin);
    spawnSkullduggers(sim, skull);
    spawnGhostPatrols(sim, ghostHappy, ghostSad);
    spawnFlag(sim, flag);

    // Close game when controllable entity touches the goal flag.
    sim.eventManager().subscribe<events::CollisionEvent>(
        [&sim](const events::CollisionEvent& evt) {
            Entity* mover = sim.world().getEntity(evt.subjectId);
            Entity* other = sim.world().getEntity(evt.otherId);
            if (!mover || !other) return;
            if (!mover->isControllable()) return;

            const bool* isFlag = other->component<bool>("goal_flag");
            if (isFlag && *isFlag)
            {
                SDL_Event quit{};
                quit.type = SDL_EVENT_QUIT;
                SDL_PushEvent(&quit);
            }
        },
        events::EventPriority::High);

    return createPacmanPlayer(sim, idle, move, atk);
}

void populateServerEnvironment(Simulation&) {}
Entity* spawnServerPlayer(Simulation&, PlayerId) { return nullptr; }
Entity* spawnClientRemotePlayer(Simulation&, SDL_Renderer*, PlayerId) { return nullptr; }

} // namespace scene
