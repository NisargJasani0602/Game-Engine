#pragma once

#include <SDL3/SDL.h>

#include "../engine/simulation.h"

namespace scene
{

Entity* populateClientScene(Simulation& simulation, SDL_Renderer* renderer);
Entity* populateServerScene(Simulation& simulation);

}
