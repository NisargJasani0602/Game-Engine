#include "client_app.h"
#include "../engine/engine.h"
#include "../game/scene_factory.h"
#include "../input_handler.h"

#include <iostream>

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;

    Engine engine;
    if (!engine.init("Client", 1200, 800))
    {
        std::cerr << "Failed to init engine" << std::endl;
        return 1;
    }

    if (Entity* player = scene::populateClientScene(engine.simulation(), engine.getRenderer()))
    {
        input_handler::setControlledEntity(player);
    }

    engine.run();
    engine.cleanup();
    return 0;
}
