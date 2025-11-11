#include "input_handler.h"
#include "input.h"

#include <algorithm>
#include <cstdint>
#include <unordered_map>

#include "engine/world.h"
#include "engine/event_bus.h"

namespace input_handler {

static Entity* gControlledEntity = nullptr;
static bool gPaused = false;

static scaling::Controller* gScaler = nullptr;
static SDL_Renderer* gRenderer = nullptr;
static std::vector<Entity>* gEntities = nullptr;
static loopy::time::Timeline* gTimeline = nullptr;
static World* gWorld = nullptr;
static World::EntityId gControlledEntityId = World::InvalidId;
static ReplayRecorder* gReplayRecorder = nullptr;
static EventBus* gEventBus = nullptr;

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

void setReplayRecorder(ReplayRecorder* recorder) {
    gReplayRecorder = recorder;
}

void setEventBus(EventBus* bus) {
    gEventBus = bus;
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

static float entityScale(const Entity& ent)
{
    float scale = ent.getScale();
    if (const float* componentScale = ent.component<float>("scale"))
    {
        scale = *componentScale;
    }
    return scale;
}

static SDL_FRect entityRect(const Entity& ent)
{
    float scale = entityScale(ent);
    if (const SDL_FRect* bounds = ent.component<SDL_FRect>("bounds"))
    {
        return SDL_FRect{bounds->x, bounds->y, bounds->w * scale, bounds->h * scale};
    }
    return SDL_FRect{ent.getX(), ent.getY(), ent.getWidth() * scale, ent.getHeight() * scale};
}

static SDL_FRect expandedRect(const SDL_FRect& rect, float expandX, float expandY)
{
    return SDL_FRect{
        rect.x - expandX,
        rect.y - expandY,
        rect.w + expandX * 2.0f,
        rect.h + expandY * 2.0f
    };
}

static bool rectsOverlap(const SDL_FRect& a, const SDL_FRect& b)
{
    return !(a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y);
}

static void notifyAttackEnemyHit(Entity& attacker)
{
    if (!gWorld || !gEventBus)
    {
        return;
    }

    const auto* attackIdComp = attacker.component<std::uint32_t>("attack_sequence_active");
    if (!attackIdComp || *attackIdComp == 0)
    {
        return;
    }
    const std::uint32_t attackId = *attackIdComp;

    const SDL_FRect attackerRect = expandedRect(entityRect(attacker), 25.0f, 10.0f);
    for (auto& candidate : gWorld->entities())
    {
        if (&candidate == &attacker || candidate.isDisabled() || !candidate.isEnemy())
        {
            continue;
        }

        if (rectsOverlap(attackerRect, entityRect(candidate)))
        {
            const std::uint32_t* lastAttack = candidate.component<std::uint32_t>("enemy_last_hit_attack_id");
            if (lastAttack && *lastAttack == attackId)
            {
                continue;
            }

            candidate.setComponent("enemy_last_hit_attack_id", attackId);
            gEventBus->emit(EventBus::EventType::PlayerAttackEnemy, attacker, candidate);
            break;
        }
    }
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

    const bool moveIntent = cmd.moveLeft || cmd.moveRight || cmd.moveUp || cmd.moveDown;

    // --- Attack latch timer ---
    constexpr float kAttackDurationSeconds = 0.35f;
    const float rawDt = gTimeline ? static_cast<float>(gTimeline->deltaSeconds()) : 0.0f;
    const float dt = rawDt > 0.0f ? rawDt : (1.0f / 60.0f);

    float attackTimer = 0.0f;
    if (const float* timer = ent->component<float>("attack_timer"))
    {
        attackTimer = *timer;
    }

    bool attackPressed = input::pressed(SDL_SCANCODE_J);
    cmd.attackPressed = attackPressed;
    cmd.moveIntent = moveIntent;
    ent->setInputCommand(cmd);
    if (attackPressed && attackTimer <= 0.0f)
    {
        attackTimer = kAttackDurationSeconds;
        ent->setComponent("attack_timer", attackTimer);
        std::uint32_t attackSequence = 1;
        if (const auto* counter = ent->component<std::uint32_t>("attack_sequence_counter"))
        {
            attackSequence = *counter + 1;
        }
        ent->setComponent("attack_sequence_counter", attackSequence);
        ent->setComponent("attack_sequence_active", attackSequence);
        ent->setComponent("anim_state", 2);
        applyAnimationConfig(*ent, "anim_attack");
        if (ent->isControllable())
        {
            notifyAttackEnemyHit(*ent);
        }
        return;
    }

    if (attackTimer > 0.0f)
    {
        if (ent->isControllable())
        {
            notifyAttackEnemyHit(*ent);
        }
        attackTimer = std::max(0.0f, attackTimer - dt);
        ent->setComponent("attack_timer", attackTimer);
        if (attackTimer > 0.0f)
        {
            return;
        }
        ent->setComponent("attack_sequence_active", static_cast<std::uint32_t>(0));
    }

    // --- three-state machine: 0=Idle, 1=Move, 2=Attack ---

    const Entity::InputCommand& c = ent->getInputCommand();
    int wanted = 0; // Idle
    if (attackPressed) {
        wanted = 2; // Attack takes precedence this frame
    } else if (c.moveLeft || c.moveRight || c.moveUp || c.moveDown) {
        wanted = 1; // Move
    }

    // read current
    int current = 0;
    if (auto s = ent->component<int>("anim_state")) current = *s;

    // swap if changed
    if (wanted != current) {
        ent->setComponent("anim_state", wanted);
        switch (wanted) {
            case 2: applyAnimationConfig(*ent, "anim_attack"); break;
            case 1: applyAnimationConfig(*ent, "anim_move");   break;
            default:applyAnimationConfig(*ent, "anim_idle");   break;
        }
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

    if (gReplayRecorder && gReplayRecorder->isReplaying())
    {
        if (input::pressed(SDL_SCANCODE_T))
        {
            gReplayRecorder->on_event({ReplayRecorder::EventType::ReplayComplete, 0});
        }
        return;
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
