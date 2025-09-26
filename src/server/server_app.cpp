#include "server_app.h"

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
}

void ServerApp::stop()
{
    running_ = false;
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

    const double deltaSeconds = gameTimeline_.tick();
    accumulator_ += deltaSeconds;

    while (accumulator_ >= fixedStep_)
    {
        accumulator_ -= fixedStep_;
        ++frame_;
        simulation_.update(fixedStep_, frame_, false);

        {
            std::lock_guard<std::mutex> lock(snapshotMutex_);
            lastSnapshot_ = simulation_.snapshot(frame_);
        }
    }

    if (accumulator_ < fixedStep_)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

SimulationSnapshot ServerApp::latestSnapshot() const
{
    std::lock_guard<std::mutex> lock(snapshotMutex_);
    return lastSnapshot_;
}

Simulation& ServerApp::simulation()
{
    return simulation_;
}

} // namespace server
