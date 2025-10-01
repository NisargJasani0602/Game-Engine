// Use Engine and Entity to create a window with three entities
#include "engine/engine.h"
#include "engine/entity.h"
#include "game/scene_factory.h"
#include "input_handler.h"
#include "network/client_network.h"
#include <SDL3/SDL_log.h>

const int gameWindowWidth = 1200;
const int gameWindowHeight = 800;
// float globalScale = 1.0f;
// float globalScale = 1.0f;
const static char* gameWindowTitle = "Feeling Loopy";
Engine engine;
int main(int argc, char** argv) {
    if (!engine.init(gameWindowTitle, gameWindowWidth, gameWindowHeight)) {
        return 1;
    }
    net::ClientNetwork network;
    PlayerId playerId = network.connect("tcp://localhost:5555", "tcp://localhost:5556");
    if (playerId.value == 0)
    {
        return 1;
    }
    const std::string dedicatedEndpoint = network.dedicatedEndpoint();
    SDL_Log("Assigned dedicated endpoint: %s", dedicatedEndpoint.c_str());
    engine.setDedicatedEndpoint(dedicatedEndpoint);
    SDL_Log("Registered with server as player %u", playerId.value);
    engine.setClientNetwork(&network, playerId);

    bool p2p = false;
    std::string pubBind;
    std::vector<std::string> peers;
    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];
        if (arg == "--p2p") p2p = true;
        else if (arg == "--pub" && i + 1 < argc) { pubBind = argv[++i]; }
        else if (arg == "--peers" && i + 1 < argc) {
            std::string list = argv[++i];
            size_t start = 0;
            while (start < list.size()) {
                size_t comma = list.find(',', start);
                if (comma == std::string::npos) comma = list.size();
                peers.emplace_back(list.substr(start, comma - start));
                start = comma + 1;
            }
        }
    }

    if (p2p)
    {
        if (pubBind.empty()) pubBind = "tcp://*:6000";
        if (engine.enableP2P(pubBind, peers))
        {
            PlayerCommand p2pNotify{};
            p2pNotify.type = CommandType::PreferP2P;
            p2pNotify.frame = 0;
            p2pNotify.playerId = playerId;
            (void)network.sendCommand(p2pNotify);
        }
        else
        {
            SDL_Log("P2P setup failed; using server relay");
        }
    }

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
