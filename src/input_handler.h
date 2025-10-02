#pragma once

#include <SDL3/SDL.h>
#include "engine/entity.h"
#include "engine/scaling.h"
#include "engine/time/timeline.h"

namespace input_handler {

struct KeyMap {
    SDL_Scancode up;
    SDL_Scancode down;
    SDL_Scancode left;
    SDL_Scancode right;
    SDL_Scancode jump;
};

void setControlledEntity(Entity* e);

void setKeyMapFor(Entity* e, const KeyMap& map);
void clearKeyMapFor(Entity* e);

void setDefaultKeyMap(const KeyMap& map);

void handleInput();

void handleEvent(const SDL_Event& e);

bool isPaused();

void setScalingController(scaling::Controller* controller, SDL_Renderer* renderer, std::vector<Entity>* entities);

void setGameTimeline(loopy::time::Timeline* timeline);

float getMoveSpeed();
float getJumpImpulse();

}
