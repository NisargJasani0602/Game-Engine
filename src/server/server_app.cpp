#include "server_app.h"

#include "../game/scene_factory.h"

#include <chrono>
#include <thread>

namespace server
{

ServerApp::ServerApp()
    : running_(false)
    , frame_(0)
    , gameTimeline_(&realTimeline_)
    , accumulator_(0.0)
    , fixedStep_(simulation_.physics().fixedDelta())
{
}

void ServerApp::start()
{
    running_ = true;
    realTimeline_.start();
    gameTimeline_.start();
    network_.start("tcp://*:5555", "tcp://*:5556");
}

void ServerApp::stop()
{
    running_ = false;
    network_.stop();
}

void ServerApp::enqueueCommand(const PlayerCommand& command)
{
    simulation_.commandQueue().push(command);
}

void ServerApp::tick()
{
    if (!running_)
    {
        return;
    }

    const double realDelta = realTimeline_.tick();
    (void)realDelta;
    const double deltaSeconds = gameTimeline_.tick();
    accumulator_ += deltaSeconds;

    PlayerCommand command;
    while (network_.pollCommand(command))
    {
        if (command.type == CommandType::Register)
        {
            scene::spawnServerPlayer(simulation_, command.playerId);
        }
        else
        {
            simulation_.commandQueue().push(command);
        }
    }

    while (accumulator_ >= fixedStep_)
    {
        accumulator_ -= fixedStep_;
        ++frame_;
        simulation_.update(fixedStep_, frame_, false);
        network_.broadcastSnapshot(simulation_.snapshot(frame_));
    }

    if (accumulator_ < fixedStep_)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

Simulation& ServerApp::simulation()
{
    return simulation_;
}

} // namespace server
