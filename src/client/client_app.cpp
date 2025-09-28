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
        // Include full local state so server can mirror the controllable entity
        command.x = entity.getX();
        command.y = entity.getY();
        command.vx = entity.getVelocityX();
        command.vy = entity.getVelocityY();
        command.jumping = entity.isJumping();
        break;
    }

    return command;
}

} // namespace client
