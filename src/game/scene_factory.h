#pragma once

#include <SDL3/SDL.h>

#include "../engine/simulation.h"
#include "../engine/net_types.h"

namespace scene
{

Entity* populateClientScene(Simulation& simulation, SDL_Renderer* renderer);
void populateServerEnvironment(Simulation& simulation);
Entity* spawnServerPlayer(Simulation& simulation, PlayerId preferred);
Entity* spawnClientRemotePlayer(Simulation& simulation, SDL_Renderer* renderer, PlayerId id);

}
