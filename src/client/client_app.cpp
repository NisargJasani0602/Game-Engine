#include "client_app.h"

namespace client
{

ClientApp::ClientApp(Simulation& simulation)
    : simulation_(simulation)
{
}

PlayerCommand ClientApp::captureCommand(std::uint64_t nextFrame) const
{
    PlayerCommand command;
    command.frame = nextFrame;
    command.playerId = simulation_.localPlayerId();

    for (const auto& entity : simulation_.world().entities())
    {
        if (entity.isDisabled() || !entity.isControllable())
        {
            continue;
        }

        command.input = entity.getInputCommand();
        break;
    }

    return command;
}

} // namespace client
