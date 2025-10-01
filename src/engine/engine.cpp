#include "engine.h"

#include "time/timeline.h"
#include "../input.h"
#include "../input_handler.h"
#include "../network/client_network.h"
#include "../game/scene_factory.h"
#include <utility>
#include <iostream>

Engine::Engine()
    : window_(nullptr)
    , renderer_(nullptr)
    , renderSystem_(nullptr)
    , clientApp_(simulation_)
    , clientNetwork_(nullptr)
{}

void Engine::setClientNetwork(net::ClientNetwork* network, PlayerId playerId)
{
    clientNetwork_ = network;
    localPlayerId_ = playerId;
    if (network)
    {
        simulation_.setMode(Simulation::Mode::Replica);
    }
    else
    {
        simulation_.setMode(Simulation::Mode::Authority);
    }
    simulation_.setLocalPlayerId(localPlayerId_);
}

void Engine::setLocalPlayer(Entity* entity, PlayerId playerId)
{
    localPlayer_ = entity;
    localPlayerId_ = playerId;
    if (entity)
    {
        simulation_.registerPlayer(entity, playerId);
    }
    simulation_.setLocalPlayerId(localPlayerId_);
}

void Engine::setDedicatedEndpoint(const std::string& endpoint)
{
    if (endpoint.empty())
    {
        dedicatedReady_ = false;
        dedicatedClient_.disconnect();
        return;
    }

    dedicatedReady_ = dedicatedClient_.connect(endpoint);
    if (!dedicatedReady_)
    {
        SDL_Log("Failed to connect dedicated channel to %s", endpoint.c_str());
    }
}

bool Engine::enableP2P(const std::string& publishBindEndpoint, const std::vector<std::string>& peerSubscribeEndpoints)
{
    p2pPublishBind_ = publishBindEndpoint;
    p2pPeerEndpoints_ = peerSubscribeEndpoints;

    if (publishBindEndpoint.empty())
    {
        SDL_Log("P2P disabled: no publish endpoint provided");
        p2pEnabled_ = false;
        p2pStarted_ = false;
        return false;
    }

    if (peerNetwork_.start(publishBindEndpoint, peerSubscribeEndpoints))
    {
        p2pEnabled_ = true;
        p2pStarted_ = true;
        return true;
    }

    SDL_Log("Failed to start peer network; staying in server-relay mode");
    p2pEnabled_ = false;
    p2pStarted_ = false;
    return false;
}

Engine::~Engine()
{
    cleanup();
}

bool Engine::init(const char *title, int width, int height)
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return false;
    }

    if (!SDL_CreateWindowAndRenderer(title, width, height, 0, &window_, &renderer_))
    {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        SDL_Quit();
        return false;
    }

    SDL_SetWindowResizable(window_, true);
    renderSystem_.setRenderer(renderer_);
    scaler_.init(window_, renderer_, width, height, simulation_.world().entities());
    input_handler::setScalingController(&scaler_, renderer_, &simulation_.world().entities());
    simulation_.setRemotePlayerFactory([this](PlayerId id) {
        return scene::spawnClientRemotePlayer(simulation_, renderer_, id);
    });
    return true;
}


void Engine::run()
{
    if (!window_ || !renderer_)
    {
        return;
    }

    bool running = true;
    SDL_Event event;
    unsigned long long frame = 0ULL;
    std::uint64_t lastSnapshotFrame = 0;
    std::uint64_t lastCommandFrameSent = 0;

    loopy::time::Timeline realTimeline;
    loopy::time::Timeline gameTimeline(&realTimeline);
    realTimeline.start();
    gameTimeline.start();
    input_handler::setGameTimeline(&gameTimeline);

    double accumulator = 0.0;

    while (running)
    {
        const double realDelta = realTimeline.tick();
        (void)realDelta;
        const double gameDelta = gameTimeline.tick();
        accumulator += gameDelta;

        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT)
            {
                running = false;
            }
            else if (event.type == SDL_EVENT_MOUSE_WHEEL)
            {
                scaler_.onMouseWheel(event, window_);
            }
            input_handler::handleEvent(event);
        }

        input::detect();
        input_handler::handleInput();

        if (clientNetwork_ && !dedicatedReady_)
        {
            const std::string endpoint = clientNetwork_->dedicatedEndpoint();
            if (!endpoint.empty())
            {
                setDedicatedEndpoint(endpoint);
            }
            else
            {
                static bool warnedNoDedicated = false;
                if (!warnedNoDedicated)
                {
                    SDL_Log("Dedicated channel not available; client will not receive authoritative snapshots until configured.");
                    warnedNoDedicated = true;
                }
            }
        }

        const double fixedStep = static_cast<double>(simulation_.physics().fixedDelta());

        bool didStep = false;
        while (accumulator >= fixedStep)
        {
            accumulator -= fixedStep;
            ++frame;
            didStep = true;

            simulation_.update(fixedStep, frame, input_handler::isPaused());
        }

        if (simulation_.mode() == Simulation::Mode::Authority)
        {
            PlayerCommand localCmd = clientApp_.captureCommand(frame + 1);
            localCmd.type = CommandType::Input;
            localCmd.playerId = localPlayerId_;
            simulation_.commandQueue().push(localCmd);
        }

        static double commandAccumulator = 0.0;
        commandAccumulator += realDelta;
        while (commandAccumulator >= fixedStep)
        {
            commandAccumulator -= fixedStep;

            PlayerCommand netCmd = clientApp_.captureCommand(lastCommandFrameSent + 1);
            netCmd.type = CommandType::Input;
            netCmd.playerId = localPlayerId_;

            if (dedicatedReady_)
            {
                if (auto snapshotOpt = dedicatedClient_.request(netCmd))
                {
                    lastCommandFrameSent = netCmd.frame;
                    bool includePlayers = !p2pEnabled_;
                    if (!includePlayers)
                    {
                        snapshotOpt->players.clear();
                    }
                    simulation_.applySnapshot(*snapshotOpt, includePlayers);
                }
                else
                {
                    SDL_Log("Dedicated channel request failed; inputs dropped for frame %llu", static_cast<unsigned long long>(netCmd.frame));
                }
            }
            else
            {
                static bool warnedMissingDedicated = false;
                if (!warnedMissingDedicated)
                {
                    SDL_Log("No dedicated channel configured; synchronous mode required");
                    warnedMissingDedicated = true;
                }
            }

            if (p2pEnabled_ && p2pStarted_)
            {
                if (Entity* ent = simulation_.entityForPlayer(localPlayerId_))
                {
                    PlayerState ps;
                    ps.frame = frame + 1;
                    ps.playerId = localPlayerId_;
                    ps.x = ent->getX();
                    ps.y = ent->getY();
                    ps.vx = ent->getVelocityX();
                    ps.vy = ent->getVelocityY();
                    ps.jumping = ent->isJumping();
                    peerNetwork_.publish(ps);
                }
            }
        }

        if (p2pEnabled_ && p2pStarted_)
        {
            PlayerState incoming;
            while (peerNetwork_.poll(incoming))
            {
                if (incoming.playerId.value == localPlayerId_.value) continue;
                SimulationSnapshot peerSnap;
                peerSnap.frame = incoming.frame;
                peerSnap.players.push_back(incoming);
                simulation_.applySnapshot(peerSnap, true);
            }
        }

        renderSystem_.render(simulation_.world().entities(), input_handler::isPaused());

        if (!didStep)
        {
            SDL_Delay(1);
        }
    }
}

void Engine::cleanup()
{
    if (p2pStarted_)
    {
        peerNetwork_.stop();
        p2pStarted_ = false;
    }

    for (auto &e : simulation_.world().entities())
    {
        if (SDL_Texture *tex = e.getTexture())
        {
            SDL_DestroyTexture(tex);
        }
    }

    if (renderer_)
    {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    if (window_)
    {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    SDL_Quit();
}

Entity *Engine::addEntity(const Entity &entity)
{
    const World::EntityId id = simulation_.world().addEntity(entity);
    return simulation_.world().getEntity(id);
}
