// Use Engine and Entity to create a window with three entities
#include "engine/engine.h"
#include "engine/entity.h"
#include "game/scene_factory.h"
#include "input_handler.h"
#include "network/client_network.h"

const int gameWindowWidth = 1200;
const int gameWindowHeight = 800;
// float globalScale = 1.0f;
// float globalScale = 1.0f;
const static char* gameWindowTitle = "Feeling Loopy";
Engine engine;
int main(int, char**) {
    if (!engine.init(gameWindowTitle, gameWindowWidth, gameWindowHeight)) {
        return 1;
    }
    net::ClientNetwork network;
    PlayerId playerId = network.connect("tcp://localhost:5555", "tcp://localhost:5556");
    if (playerId.value == 0)
    {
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
