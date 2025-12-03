#include "scene_factory.h"
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include "../engine/render_system.h"
#include "../engine/memory/ArkanoidBallPool.h"
#include "../input_handler.h"

namespace scene
{

// =========================================================
// Arkanoid Game Constants
// =========================================================
static constexpr float kGameWidth  = 1200.0f;
static constexpr float kGameHeight = 800.0f;
static constexpr float kWallThickness = 20.0f;

static constexpr float kPaddleWidth  = 120.0f;
static constexpr float kPaddleHeight = 20.0f;
static constexpr float kPaddleOffsetFromBottom = 60.0f;

static constexpr float kBallSize = 24.0f;

static constexpr int   kBricksRows = 6;
static constexpr int   kBricksCols = 12;
static constexpr float kBrickWidth  = 70.0f;
static constexpr float kBrickHeight = 24.0f;
static constexpr float kBrickSpacingX = 6.0f;
static constexpr float kBrickSpacingY = 6.0f;

static constexpr float kBallSpeed = 250.0f;

// Fixed-size pool for Arkanoid balls (uses custom allocator internally).
static ArkanoidBallPool gBallPool(sizeof(ArkanoidBall), 32);


// =========================================================
// Helper: create simple colored rectangle texture
// =========================================================
SDL_Texture* makeColoredTexture(SDL_Renderer* renderer, SDL_Color color, float w, float h)
{
    SDL_Surface* surf = SDL_CreateSurface(static_cast<int>(w), static_cast<int>(h), SDL_PIXELFORMAT_RGBA8888);
    if (!surf) return nullptr;

    const Uint32 mapped = SDL_MapSurfaceRGBA(surf, color.r, color.g, color.b, color.a);
    SDL_FillSurfaceRect(surf, nullptr, mapped);
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surf);
    SDL_DestroySurface(surf);
    return tex;
}


// =========================================================
// ADD WALLS (Top, Bottom, Left, Right)
// =========================================================
void addBoundaries(Simulation& simulation, SDL_Renderer* renderer)
{
    SDL_Color wallColor{180, 180, 180, 255};
    SDL_Texture* wallTex = makeColoredTexture(renderer, wallColor, kWallThickness, kGameHeight);

    auto addWall = [&](const char* name, float x, float y, float w, float h) {
        Entity wall(
            name,
            x, y,
            w, h,
            wallTex,
            1, 1, 0,
            /*gravity*/ false,
            false,
            /*platform*/ true,
            [](Entity&){}
        );
        wall.isCollidable(true);
        wall.setComponent("disable_parallax_background", true);
        simulation.addEntity(wall);
    };

    // Top
    addWall("TopWall", 0.0f, 0.0f, kGameWidth, kWallThickness);

    // Bottom
    addWall("BottomWall", 0.0f, kGameHeight - kWallThickness, kGameWidth, kWallThickness);

    // Left
    addWall("LeftWall", 0.0f, 0.0f, kWallThickness, kGameHeight);

    // Right
    addWall("RightWall", kGameWidth - kWallThickness, 0.0f, kWallThickness, kGameHeight);
}


// =========================================================
// ADD PADDLE
// =========================================================
Entity* addPaddle(Simulation& simulation, SDL_Renderer* renderer)
{
    SDL_Color paddleColor{230, 60, 60, 255};
    SDL_Texture* paddleTex = makeColoredTexture(renderer, paddleColor, kPaddleWidth, kPaddleHeight);

    float paddleX = (kGameWidth - kPaddleWidth) * 0.5f;
    float paddleY = kGameHeight - kPaddleOffsetFromBottom;

    Entity paddle(
        "ArkanoidPaddle",
        paddleX, paddleY,
        kPaddleWidth, kPaddleHeight,
        /*velocityX*/ 0.0f,
        /*velocityY*/ 0.0f,
        /*accelX*/    0.0f,
        /*accelY*/    0.0f,
        /*isMovable*/ true,
        /*isControllable*/ true,
        /*isEnemy*/ false,
        /*isPlatform*/ false,
        /*isCollidable*/ true,
        paddleTex,
        1, 1, 0,
        1.0f,
        false,
        [](Entity&){}
    );

    paddle.isCollidable(true);
    paddle.setComponent("disable_parallax_background", true);
    paddle.setComponent("camera_lock", true); // FIXED CAMERA
    paddle.setComponent("moveable", true);
    paddle.setComponent("score", 0);

    return simulation.addEntity(paddle);
}


// =========================================================
// ADD BALL
// =========================================================
void addBall(Simulation& simulation, SDL_Renderer* renderer)
{
    SDL_Color ballColor{255, 255, 255, 255};
    SDL_Texture* ballTex = makeColoredTexture(renderer, ballColor, kBallSize, kBallSize);

    float bx = (kGameWidth - kBallSize) * 0.5f;
    float by = kGameHeight - kPaddleOffsetFromBottom - 100.0f; // spawn safely above paddle, below bricks

    Entity ball(
        "ArkanoidBall",
        bx, by,
        kBallSize, kBallSize,
        /*vx*/  kBallSpeed,
        /*vy*/ -kBallSpeed,
        /*ax*/  0.0f,
        /*ay*/  0.0f,
        /*movable*/ true,
        /*controllable*/ false,
        /*enemy*/ false,
        /*platform*/ false,
        /*collidable*/ true,
        ballTex,
        1, 1, 0,
        0.5f,
        false,
        [](Entity&){}
    );

    ball.isCollidable(true);
    ball.setComponent("arkanoid_ball", true);
    ball.setComponent("disable_parallax_background", true);
    ball.setComponent("client_simulated", true); // ensure updates run in replica mode

    // NO PATH VECTORS — REAL PHYSICS
    simulation.addEntity(ball);
}

void addPooledBall() {
    float bx = (kGameWidth - kBallSize) * 0.5f;
    float by = kGameHeight - kPaddleOffsetFromBottom - 100.0f; // spawn safely above paddle, below bricks
        // Also spawn a pooled ball so the custom allocator is exercised on this scene.
        ArkanoidBall* pooled = gBallPool.spawn(bx + kBallSize * 0.5f,
            by + kBallSize * 0.5f,
            kBallSpeed,
           -kBallSpeed);
    if (!pooled)
    {
    SDL_Log("ArkanoidBallPool: failed to spawn initial ball (pool full?)");
    }
}

// =========================================================
// ADD BRICKS
// =========================================================
void addBricks(Simulation& simulation, SDL_Renderer* renderer)
{
    float totalWidth = kBricksCols * kBrickWidth +
                       (kBricksCols - 1) * kBrickSpacingX;

    float startX = (kGameWidth - totalWidth) * 0.5f;
    float startY = 120.0f;

    for (int row = 0; row < kBricksRows; ++row)
    {
        for (int col = 0; col < kBricksCols; ++col)
        {
            SDL_Color c{
                Uint8(180 + row * 10),
                Uint8(80 + col * 5),
                Uint8(180 - row * 10),
                255
            };

            SDL_Texture* brickTex =
                makeColoredTexture(renderer, c, kBrickWidth, kBrickHeight);

            float x = startX + col * (kBrickWidth + kBrickSpacingX);
            float y = startY + row * (kBrickHeight + kBrickSpacingY);

            Entity brick(
                "Brick",
                x, y,
                kBrickWidth, kBrickHeight,
                brickTex,
                1, 1, 0,
                false,
                false,
                /*platform*/ false,
                [](Entity&){}
            );

            brick.isCollidable(true);
            brick.setComponent("arkanoid_brick", true);
            brick.setComponent("disable_parallax_background", true);

            simulation.addEntity(brick);
        }
    }
}


// =========================================================
// POPULATE CLIENT SCENE
// =========================================================
Entity* populateClientScene(Simulation& simulation, SDL_Renderer* renderer)
{
    input_handler::setArkanoidBallPool(&gBallPool);
    SDL_Log("ArkanoidBallPool: registered pool in scene_factory.cpp");
    RenderSystem::setArkanoidBallPool(&gBallPool);
    gBallPool.setOnLastBallLost([](){
        SDL_Event quit{};
        quit.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&quit);
    });
    addBoundaries(simulation, renderer);
    addBricks(simulation, renderer);
    // addBall(simulation, renderer);   // visible entity-driven ball
    addPooledBall();                 // pooled ball (allocator demo + quit-on-last-ball)
    return addPaddle(simulation, renderer);
}


// =========================================================
// SERVER-SIDE (not used for single-player Arkanoid)
// =========================================================
void populateServerEnvironment(Simulation& simulation)
{
}

Entity* spawnServerPlayer(Simulation& simulation, PlayerId preferred)
{
    return nullptr;
}

Entity* spawnClientRemotePlayer(Simulation& simulation,
                                SDL_Renderer* renderer,
                                PlayerId id)
{
    return nullptr;
}

}
