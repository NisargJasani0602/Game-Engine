#include "server_app.h"

#include <chrono>
#include <iostream>
#include <thread>

int main()
{
    server::ServerApp server;
    server.start();

    std::cout << "Server started. Press Ctrl+C to stop.\n";

    while (true)
    {
        server.tick();
    }

    return 0;
}

