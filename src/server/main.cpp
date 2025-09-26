#include "server_app.h"
#include "../game/scene_factory.h"

#include <chrono>
#include <iostream>
#include <thread>

int main()
{
    server::ServerApp server;
    scene::populateServerScene(server.simulation());
    server.start();

    std::cout << "Server started. Press Ctrl+C to stop.\n";

    while (true)
    {
        server.tick();
    }

    return 0;
}
