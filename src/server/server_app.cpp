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
    simulation_.eventManager().setTimeline(&gameTimeline_);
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

    const double currentStep = static_cast<double>(simulation_.physics().fixedDelta());

    PlayerCommand command;
    while (network_.pollCommand(command))
    {
        if (command.type == CommandType::Register)
        {
            scene::spawnServerPlayer(simulation_, command.playerId);
        }
        else if (command.type == CommandType::PreferP2P)
        {
            broadcastPlayers_ = false;
        }
        else if (command.type == CommandType::Unregister)
        {
            simulation_.removePlayer(command.playerId);
        }
        else
        {
            simulation_.commandQueue().push(command);
        }
    }

    while (accumulator_ >= currentStep)
    {
        accumulator_ -= currentStep;
        ++frame_;
        simulation_.update(currentStep, frame_, false);
        SimulationSnapshot snap = simulation_.snapshot(frame_, broadcastPlayers_);
        if (!broadcastPlayers_)
        {
            snap.players.clear();
        }
        network_.broadcastSnapshot(snap);
    }

    simulation_.eventManager().process();

    if (accumulator_ < currentStep)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

Simulation& ServerApp::simulation()
{
    return simulation_;
}

}
