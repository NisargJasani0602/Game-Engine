#include "client_app.h"
#include "../engine/engine.h"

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

    engine.run();
    engine.cleanup();
    return 0;
}
