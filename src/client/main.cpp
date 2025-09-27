#include "client_app.h"
#include "../engine/engine.h"
#include "../game/scene_factory.h"
#include "../input_handler.h"
#include "../network/client_network.h"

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

    net::ClientNetwork network;
    PlayerId playerId = network.connect("tcp://localhost:5555", "tcp://localhost:5556");
    if (playerId.value == 0)
    {
        std::cerr << "Failed to register with server" << std::endl;
        return 1;
    }
    engine.setClientNetwork(&network, playerId);

    if (Entity* player = scene::populateClientScene(engine.simulation(), engine.getRenderer()))
    {
        input_handler::setControlledEntity(player);
        engine.setLocalPlayer(player, playerId);
    }

    engine.run();
    network.disconnect();
    engine.cleanup();
    return 0;
}
