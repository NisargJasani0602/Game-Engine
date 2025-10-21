#include "input_handler.h"
#include "input.h"

#include <unordered_map>
#include <algorithm>

#include "engine/world.h"

namespace input_handler {

static Entity* gControlledEntity = nullptr;
static bool gPaused = false;

static scaling::Controller* gScaler = nullptr;
static SDL_Renderer* gRenderer = nullptr;
static std::vector<Entity>* gEntities = nullptr;
static loopy::time::Timeline* gTimeline = nullptr;
static World* gWorld = nullptr;
static World::EntityId gControlledEntityId = World::InvalidId;

static float gMoveSpeed = 300.0f;   
static float gJumpImpulse = 800.0f; 

void setControlledEntity(Entity* e, World* world) {
    gWorld = world;
    gControlledEntity = e;
    if (gWorld && e) {
        gControlledEntityId = gWorld->idForEntity(e);
    } else {
        gControlledEntityId = World::InvalidId;
    }
}

static input_handler::KeyMap gDefaultMap{ SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_SPACE };
static std::unordered_map<World::EntityId, input_handler::KeyMap> gEntityKeymaps;

void setKeyMapFor(Entity* e, const input_handler::KeyMap& map) {
    if (!e || !gWorld) return;
    const World::EntityId id = gWorld->idForEntity(e);
    if (id != World::InvalidId) {
        gEntityKeymaps[id] = map;
    }
}
void clearKeyMapFor(Entity* e) {
    if (!e || !gWorld) return;
    const World::EntityId id = gWorld->idForEntity(e);
    if (id != World::InvalidId) {
        gEntityKeymaps.erase(id);
    }
}
void setDefaultKeyMap(const input_handler::KeyMap& map) {
    gDefaultMap = map;
}

void setScalingController(scaling::Controller* controller, SDL_Renderer* renderer, std::vector<Entity>* entities) {
    gScaler = controller;
    gRenderer = renderer;
    gEntities = entities;
}

void setGameTimeline(loopy::time::Timeline* timeline) {
    gTimeline = timeline;
}

static const input_handler::KeyMap& keymapFor(const Entity* e) {
    if (e && gWorld) {
        const World::EntityId id = gWorld->idForEntity(e);
        auto it = gEntityKeymaps.find(id);
        if (it != gEntityKeymaps.end()) return it->second;
    }
    return gDefaultMap;
}

static Entity* resolveEntity(World::EntityId id) {
    if (!gWorld || id == World::InvalidId) {
        return nullptr;
    }
    return gWorld->getEntity(id);
}

static void applyMovement(Entity* ent, const input_handler::KeyMap& km)
{
    if (!ent) return;

    Entity::InputCommand cmd;
    cmd.moveUp = input::down(km.up);
    cmd.moveDown = input::down(km.down);
    cmd.moveLeft = input::down(km.left);
    cmd.moveRight = input::down(km.right);
    cmd.jumpPressed = input::pressed(km.jump);

    ent->setInputCommand(cmd);

    bool allowMovement = ent->isMovable();
    if (const bool* moveableFlag = ent->component<bool>("moveable"))
    {
        allowMovement = *moveableFlag;
    }

    if (!allowMovement)
    {
        ent->setVelocityX(0.0f);
        if (!ent->getisAffectedByGravity())
        {
            ent->setVelocityY(0.0f);
        }
        return;
    }

    float vx = 0.0f;
    if (cmd.moveLeft && !cmd.moveRight)  vx = -gMoveSpeed;
    if (cmd.moveRight && !cmd.moveLeft)  vx =  gMoveSpeed;
    ent->setVelocityX(vx);

    if (!ent->getisAffectedByGravity()) {
        float vy = 0.0f;
        if (cmd.moveUp && !cmd.moveDown)    vy = -gMoveSpeed;
        if (cmd.moveDown && !cmd.moveUp)    vy =  gMoveSpeed;
        ent->setVelocityY(vy);
    } else if (cmd.jumpPressed && !ent->isJumping()) {
        ent->setVelocityY(-gJumpImpulse);
        ent->setJumping(true);
    }
}

void handleInput()
{
    if (input::pressed(SDL_SCANCODE_ESCAPE)) {
        gPaused = !gPaused;
        SDL_Log("%s", gPaused ? "Paused" : "Resumed");
        if (gTimeline) {
            gTimeline->setPaused(gPaused);
        }
    }

    if (gScaler && gRenderer && gEntities) {
        if (input::pressed(SDL_SCANCODE_N)) {
            if (gScaler->mode != scaling::ScalingMode::ProportionalLogical) {
                gScaler->setMode(scaling::ScalingMode::ProportionalLogical, gRenderer, *gEntities);
                SDL_Log("Scaling mode: Proportional (logical letterbox)");
            }
        }
        if (input::pressed(SDL_SCANCODE_M)) {
            if (gScaler->mode != scaling::ScalingMode::ConstantPixels) {
                gScaler->setMode(scaling::ScalingMode::ConstantPixels, gRenderer, *gEntities);
                SDL_Log("Scaling mode: Constant pixel size");
            }
        }
    }

    if (gTimeline) {
        if (input::pressed(SDL_SCANCODE_LEFTBRACKET)) {
            const float current = gTimeline->timeScale();
            const float next = std::max(0.5f, current - 0.1f);
            gTimeline->setTimeScale(next);
            SDL_Log("Timeline scale: %.2fx", static_cast<double>(gTimeline->timeScale()));
        }
        if (input::pressed(SDL_SCANCODE_RIGHTBRACKET)) {
            const float current = gTimeline->timeScale();
            const float next = std::min(2.0f, current + 0.1f);
            gTimeline->setTimeScale(next);
            SDL_Log("Timeline scale: %.2fx", static_cast<double>(gTimeline->timeScale()));
        }
    }

    if (gControlledEntityId != World::InvalidId) {
        if (Entity* resolved = resolveEntity(gControlledEntityId)) {
            gControlledEntity = resolved;
            applyMovement(gControlledEntity, keymapFor(gControlledEntity));
        } else {
            gControlledEntity = nullptr;
            gControlledEntityId = World::InvalidId;
        }
    }

    for (auto& kv : gEntityKeymaps) {
        Entity* entKey = resolveEntity(kv.first);
        if (!entKey || entKey == gControlledEntity) {
            continue;
        }
        applyMovement(entKey, kv.second);
    }
}

void handleEvent(const SDL_Event& e)
{
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        float mx = 0.0f, my = 0.0f;
        SDL_GetMouseState(&mx, &my);
        if (e.button.button == SDL_BUTTON_LEFT) {
            SDL_Log("Left Mouse Button Clicked at X: %f, Y: %f", mx, my);
        } else if (e.button.button == SDL_BUTTON_RIGHT) {
            SDL_Log("Right Mouse Button Clicked at X: %f, Y: %f", mx, my);
        } else if (e.button.button == SDL_BUTTON_MIDDLE) {
            SDL_Log("Middle Mouse Button Clicked at X: %f, Y: %f", mx, my);
        }
    }
}

bool isPaused() { return gPaused; }
float getMoveSpeed() { return gMoveSpeed; }
float getJumpImpulse() { return gJumpImpulse; }

}
