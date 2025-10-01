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
    for (auto& t : sessionThreads_)
    {
        if (t.joinable())
        {
            t.join();
        }
    }
    sessionThreads_.clear();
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

    // Keep server step size in sync with current physics settings
    const double currentStep = static_cast<double>(simulation_.physics().fixedDelta());

    PlayerCommand command;
    while (network_.pollCommand(command))
    {
        if (command.type == CommandType::Register)
        {
            scene::spawnServerPlayer(simulation_, command.playerId);

            network_.ensureDedicatedEndpoint(command.playerId);

            {
                std::lock_guard<std::mutex> lock(playersMutex_);
                players_.push_back(command.playerId);
            }

            if (auto socket = network_.takeDedicatedSocket(command.playerId))
            {
                sessionThreads_.emplace_back([this, playerId = command.playerId, sock = std::move(socket)]() mutable {
                    while (running_)
                    {
                        zmq::message_t request;
                        try
                        {
                            if (!sock->recv(request, zmq::recv_flags::none))
                            {
                                continue;
                            }
                        }
                        catch (const zmq::error_t&)
                        {
                            break;
                        }

                        if (request.size() == sizeof(PlayerCommand))
                        {
                            PlayerCommand cmd{};
                            std::memcpy(&cmd, request.data(), sizeof(PlayerCommand));
                            simulation_.commandQueue().push(cmd);
                        }

                        std::vector<std::uint8_t> payload;
                        while (!network_.popDedicatedReply(playerId, payload))
                        {
                            std::this_thread::sleep_for(std::chrono::milliseconds(1));
                            if (!running_) return;
                        }

                        zmq::message_t reply(payload.size());
                        if (!payload.empty())
                        {
                            std::memcpy(reply.data(), payload.data(), payload.size());
                        }
                        try
                        {
                            sock->send(reply, zmq::send_flags::none);
                        }
                        catch (const zmq::error_t&)
                        {
                            break;
                        }
                    }
                });
            }
        }
        else if (command.type == CommandType::PreferP2P)
        {
            // In hybrid P2P mode, disable broadcasting player states from the server.
            broadcastPlayers_ = false;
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
        SimulationSnapshot snap = simulation_.snapshot(frame_);
        if (!broadcastPlayers_)
        {
            snap.players.clear();
        }
        {
            std::lock_guard<std::mutex> lock(playersMutex_);
            for (const auto& pid : players_)
            {
                network_.queueSnapshotForPlayer(pid, snap);
            }
        }
    }

    if (accumulator_ < currentStep)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

Simulation& ServerApp::simulation()
{
    return simulation_;
}

} // namespace server
