#pragma once

#include <functional>

#include <SDL3/SDL.h>
#include "engine/entity.h"
#include "engine/net_types.h"
#include "engine/scaling.h"
#include "engine/time/timeline.h"
#include "engine/animation_config.h"
#include "engine/replay_recorder.h"

class World;
class ReplayRecorder;
namespace events
{
class EventManager;
}

// Forward declaration for optional Arkanoid pooling hook.
class ArkanoidBallPool;

namespace input_handler {

struct KeyMap {
    SDL_Scancode up;
    SDL_Scancode down;
    SDL_Scancode left;
    SDL_Scancode right;
    SDL_Scancode jump;
};

void setControlledEntity(Entity* e, World* world);

void setKeyMapFor(Entity* e, const KeyMap& map);
void clearKeyMapFor(Entity* e);

void setDefaultKeyMap(const KeyMap& map);

void handleInput();

void handleEvent(const SDL_Event& e);

bool isPaused();

void setScalingController(scaling::Controller* controller, SDL_Renderer* renderer, std::vector<Entity>* entities);

void setGameTimeline(loopy::time::Timeline* timeline);

void setReplayRecorder(ReplayRecorder* recorder);

void setEventSystem(events::EventManager* manager,
                    std::function<PlayerId(World::EntityId)> playerResolver);

float getMoveSpeed();
float getJumpImpulse();

// Optional: allow Arkanoid scenes to hook a ball pool for spawning on keypress.
void setArkanoidBallPool(ArkanoidBallPool* pool);

}
