#include "server_app.h"
#include "../engine/net_types.h"
#include "../game/scene_factory.h"

#include <chrono>
#include <iostream>
#include <thread>

int main(int argc, char** argv)
{
    server::ServerApp server;
    scene::populateServerEnvironment(server.simulation());
    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];
        if (arg == "--env-only" || arg == "--no-player-updates")
        {
            server.setBroadcastPlayers(false);
        }
    }
    server.start();

    std::cout << "Server started. Press Ctrl+C to stop.\n";

    while (true)
    {
        server.tick();
    }

    return 0;
}
