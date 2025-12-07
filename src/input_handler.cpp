#include "input_handler.h"
#include "input.h"

#include <unordered_map>
#include <algorithm>
#include <utility>
#include <string>

#include "engine/event_manager.h"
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
static ReplayRecorder* gReplayRecorder = nullptr;
static events::EventManager* gEventManager = nullptr;
static std::function<PlayerId(World::EntityId)> gPlayerResolver;

static float gMoveSpeed = 300.0f;   
static float gJumpImpulse = 800.0f; 
static constexpr Uint32 kChordWindowMs = 200;

struct ChordKeyState
{
    Uint64 pressTime = 0;
    bool consumed = false;
};

struct ChordBinding
{
    std::vector<SDL_Scancode> keys;
    std::string name;
};

static std::unordered_map<SDL_Scancode, ChordKeyState> gChordKeyStates;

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

void setEventSystem(events::EventManager* manager,
                    std::function<PlayerId(World::EntityId)> playerResolver)
{
    gEventManager = manager;
    gPlayerResolver = std::move(playerResolver);
}

static void queueReplayAction(events::ReplayAction action, std::uint64_t frame = 0)
{
    if (!gEventManager)
    {
        return;
    }
    events::ReplayEvent evt;
    evt.action = action;
    evt.frame = frame;
    gEventManager->queue(std::move(evt), events::EventPriority::Normal);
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

static void chordBeginFrame()
{
    for (auto& kv : gChordKeyStates)
    {
        kv.second.consumed = false;
        if (!input::down(kv.first))
        {
            kv.second.pressTime = 0;
        }
    }
}

static void ensureTracked(const std::vector<ChordBinding>& bindings)
{
    for (const auto& binding : bindings)
    {
        for (SDL_Scancode sc : binding.keys)
        {
            gChordKeyStates.emplace(sc, ChordKeyState{});
        }
    }
}

static void emitChordEvent(const std::string& name, World::EntityId entityId)
{
    if (!gEventManager || !gWorld || entityId == World::InvalidId)
    {
        return;
    }
    events::InputChordEvent evt;
    evt.chordName = name;
    evt.entityId = entityId;
    evt.playerId = gPlayerResolver ? gPlayerResolver(entityId) : PlayerId{};
    evt.frame = static_cast<std::uint64_t>(SDL_GetTicks());
    evt.replicated = false;
    gEventManager->queue(std::move(evt), events::EventPriority::Normal);
    SDL_Log("Input chord fired: %s (entity %u)", name.c_str(), static_cast<unsigned>(entityId));
}

static void processChordBindings(const std::vector<ChordBinding>& bindings,
                                 World::EntityId entityId)
{
    ensureTracked(bindings);

    for (const auto& binding : bindings)
    {
        bool chordTriggeredThisFrame = false;
        bool allKeysPending = true;
        Uint64 oldestPress = SDL_GetTicks();
        Uint64 newestPress = 0;

        for (SDL_Scancode key : binding.keys)
        {
            auto it = gChordKeyStates.find(key);
            if (it == gChordKeyStates.end())
            {
                allKeysPending = false;
                break;
            }

            ChordKeyState& state = it->second;
            if (input::pressed(key))
            {
                state.pressTime = SDL_GetTicks();
                chordTriggeredThisFrame = true;
            }

            if (state.pressTime == 0)
            {
                allKeysPending = false;
                break;
            }

            oldestPress = std::min(oldestPress, state.pressTime);
            newestPress = std::max(newestPress, state.pressTime);
        }

        if (chordTriggeredThisFrame && allKeysPending && (newestPress - oldestPress <= kChordWindowMs))
        {
            bool alreadyConsumed = false;
            for (SDL_Scancode key : binding.keys)
            {
                if (gChordKeyStates[key].consumed)
                {
                    alreadyConsumed = true;
                    break;
                }
            }

            if (!alreadyConsumed)
            {
                emitChordEvent(binding.name, entityId);
                for (SDL_Scancode key : binding.keys)
                {
                    gChordKeyStates[key].consumed = true;
                    gChordKeyStates[key].pressTime = 0;
                }
            }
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

    if (!gEventManager || !gWorld)
    {
        return;
    }

    const World::EntityId entityId = gWorld->idForEntity(ent);
    if (entityId == World::InvalidId)
    {
        return;
    }

    const std::vector<ChordBinding> chordBindings = {
        { { SDL_SCANCODE_LSHIFT, km.left }, "DashLeft" },
        { { SDL_SCANCODE_LSHIFT, km.right }, "DashRight" },
        { { SDL_SCANCODE_W, SDL_SCANCODE_SPACE }, "TurboFire" },
        { { SDL_SCANCODE_W, SDL_SCANCODE_A, SDL_SCANCODE_D }, "SuperDash" }
    };
    processChordBindings(chordBindings, entityId);

    events::InputEvent evt;
    evt.entityId = entityId;
    evt.playerId = gPlayerResolver ? gPlayerResolver(entityId) : PlayerId{};
    evt.command = cmd;
    evt.frame = static_cast<std::uint64_t>(SDL_GetTicks());
    evt.replicated = false;
    gEventManager->queue(std::move(evt), events::EventPriority::Low);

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
            queueReplayAction(events::ReplayAction::ReplayComplete);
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

    chordBeginFrame();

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
