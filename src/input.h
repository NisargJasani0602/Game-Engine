#pragma once

#include <SDL3/SDL.h>
#include <vector>

namespace input {

void detect();

bool down(SDL_Scancode sc);
bool pressed(SDL_Scancode sc);
bool released(SDL_Scancode sc);

const std::vector<SDL_Scancode>& downKeys();

}
