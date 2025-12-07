#include "engine.h"
#include "replay_recorder.h"
#include "../game/bullet_system.h"

Engine::Engine()
    : window_(nullptr)
    , renderer_(nullptr)
    , renderSystem_(nullptr)
    , clientApp_(simulation_)
    , camera(1, 1)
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

void Engine::enableP2P(const std::string& publishBindEndpoint, const std::vector<std::string>& peerSubscribeEndpoints)
{
    p2pEnabled_ = true;
    p2pPublishBind_ = publishBindEndpoint;
    p2pPeerEndpoints_ = peerSubscribeEndpoints;
}

void Engine::addUpdateCallback(std::function<void(Uint64)> callback)
{
    updateCallbacks_.push_back(std::move(callback));
}

net::PeerNetwork* Engine::getP2PNetwork()
{
    return &peerNetwork_;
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
    bullet::init(renderer_);
    scaler_.init(window_, renderer_, width, height, simulation_.world().entities());
    input_handler::setScalingController(&scaler_, renderer_, &simulation_.world().entities());
    input_handler::setEventSystem(&simulation_.eventManager(),
                                  [this](World::EntityId id) {
                                      return simulation_.playerForEntity(id);
                                  });
    camera = Camera(width, height);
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
    bool haveSnapshot = false;
    std::uint64_t lastCommandFrameSent = 0;

    loopy::time::Timeline realTimeline;
    loopy::time::Timeline gameTimeline(&realTimeline);
    realTimeline.start();
    gameTimeline.start();
    input_handler::setGameTimeline(&gameTimeline);
    simulation_.eventManager().setTimeline(&gameTimeline);

    ReplayRecorder replayRecorder(&gameTimeline, simulation_);
    input_handler::setReplayRecorder(&replayRecorder);
    auto replayHandlerId = simulation_.eventManager().subscribe<events::ReplayEvent>(
        [&replayRecorder](const events::ReplayEvent& evt) {
            ReplayRecorder::Event mapped;
            mapped.frame = evt.frame;
            switch (evt.action)
            {
                case events::ReplayAction::StartRecording:
                    mapped.type = ReplayRecorder::EventType::StartRecording;
                    break;
                case events::ReplayAction::StopRecording:
                    mapped.type = ReplayRecorder::EventType::StopRecording;
                    break;
                case events::ReplayAction::PlayRecording:
                    mapped.type = ReplayRecorder::EventType::PlayRecording;
                    break;
                case events::ReplayAction::ReplayComplete:
                    mapped.type = ReplayRecorder::EventType::ReplayComplete;
                    break;
                case events::ReplayAction::Snapshot:
                    mapped.type = ReplayRecorder::EventType::Snapshot;
                    break;
            }
            replayRecorder.on_event(mapped);
        },
        events::EventPriority::Background);

    auto queueReplayAction = [this](events::ReplayAction action, std::uint64_t frame) {
        events::ReplayEvent evt;
        evt.action = action;
        evt.frame = frame;
        simulation_.eventManager().queue(std::move(evt), events::EventPriority::Low);
    };

    double accumulator = 0.0;

    while (running)
    {
        const double realDelta = realTimeline.tick();
        (void)realDelta;
        const double gameDelta = gameTimeline.tick();
        accumulator += gameDelta;

        for (const auto& callback : updateCallbacks_) {
            callback(SDL_GetTicks());
        }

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
            else if (event.type == SDL_EVENT_KEY_DOWN && event.key.repeat == 0)
            {
                const SDL_Keycode key = event.key.key;
                if (key == SDLK_R && !replayRecorder.isRecording() && !replayRecorder.isReplaying())
                {
                    SDL_Log("ReplayRecorder: Start Recording");
                    queueReplayAction(events::ReplayAction::StartRecording, static_cast<std::uint64_t>(frame));
                }
                else if (key == SDLK_T)
                {
                    if (replayRecorder.isRecording())
                    {
                        SDL_Log("ReplayRecorder: Stop Recording");
                        queueReplayAction(events::ReplayAction::StopRecording, static_cast<std::uint64_t>(frame));
                    }
                    else if (replayRecorder.isReplaying())
                    {
                        SDL_Log("ReplayRecorder: Cancel Replay");
                        queueReplayAction(events::ReplayAction::ReplayComplete, static_cast<std::uint64_t>(frame));
                    }
                }
                else if (key == SDLK_Y && !replayRecorder.isRecording() && !replayRecorder.isReplaying())
                {
                    SDL_Log("ReplayRecorder: Play Recording");
                    queueReplayAction(events::ReplayAction::PlayRecording, static_cast<std::uint64_t>(frame));
                }
            }
            else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT)
            {
                if (localPlayer_)
                {
                    float mx = 0.0f;
                    float my = 0.0f;
                    SDL_GetMouseState(&mx, &my);
                    const float worldX = mx + static_cast<float>(camera.positionX);
                    const float worldY = my + static_cast<float>(camera.positionY);
                    bullet::spawnTowardPoint(*localPlayer_, worldX, worldY);
                }
            }
            input_handler::handleEvent(event);
        }

        if (input::pressed(SDL_SCANCODE_SPACE))
        {
            // keep existing input handling alive; handled via input_handler
        }

        input::detect();
        input_handler::handleInput();
        simulation_.eventManager().process();

        const bool isReplaying = replayRecorder.isReplaying();

        SimulationSnapshot snapshot;
        if (!isReplaying && !input_handler::isPaused() && clientNetwork_)
        {
            snapshot = clientNetwork_->latestSnapshot();
            if (snapshot.frame > lastSnapshotFrame)
            {
                lastSnapshotFrame = snapshot.frame;
                haveSnapshot = true;
                simulation_.applySnapshot(snapshot, !p2pEnabled_);
            }
        }

        const double fixedStep = static_cast<double>(simulation_.physics().fixedDelta());

        bool didStep = false;
        if (!isReplaying)
        {
            while (accumulator >= fixedStep)
            {
                accumulator -= fixedStep;
                ++frame;
                didStep = true;

                simulation_.update(fixedStep, frame, input_handler::isPaused());
                if (!input_handler::isPaused())
                {
                    bullet::update(static_cast<float>(fixedStep));
                }
            }
        }
        else
        {
            accumulator = 0.0;
        }

        if (!isReplaying && simulation_.mode() == Simulation::Mode::Authority)
        {
            PlayerCommand localCmd = clientApp_.captureCommand(frame + 1);
            localCmd.type = CommandType::Input;
            localCmd.playerId = localPlayerId_;
            simulation_.commandQueue().push(localCmd);
        }

        static double commandAccumulator = 0.0;
        if (!isReplaying)
        {
            commandAccumulator += realDelta;
            while (commandAccumulator >= fixedStep)
            {
                commandAccumulator -= fixedStep;
                if (p2pEnabled_)
                {
                    Entity* ent = simulation_.entityForPlayer(localPlayerId_);
                    if (ent)
                    {
                        PlayerState ps;
                        ps.frame = frame + 1;
                        ps.playerId = localPlayerId_;
                        ps.x = ent->getX();
                        ps.y = ent->getY();
                        ps.vx = ent->getVelocityX();
                        ps.vy = ent->getVelocityY();
                        ps.jumping = ent->isJumping();
                        ps.scale = ent->getScale();

                        if (!p2pPublishBind_.empty())
                        {
                            static bool p2pStarted = false;
                            if (!p2pStarted)
                            {
                                peerNetwork_.start(p2pPublishBind_, p2pPeerEndpoints_);
                                p2pStarted = true;
                            }
                        }
                        peerNetwork_.publish(ps);

                        if (clientNetwork_)
                        {
                            PlayerCommand netCmd = clientApp_.captureCommand(lastCommandFrameSent + 1);
                            netCmd.type = CommandType::Input;
                            netCmd.playerId = localPlayerId_;
                            (void)clientNetwork_->sendCommand(netCmd);
                        }
                    }
                }
                else if (clientNetwork_)
                {
                    PlayerCommand netCmd = clientApp_.captureCommand(lastCommandFrameSent + 1);
                    netCmd.type = CommandType::Input;
                    netCmd.playerId = localPlayerId_;
                    if (clientNetwork_->sendCommand(netCmd))
                    {
                        lastCommandFrameSent = netCmd.frame;
                    }
                    else
                    {
                        SDL_Log("Failed to send command for player %u", netCmd.playerId.value);
                    }
                }
            }
        }
        else
        {
            commandAccumulator = 0.0;
        }

        if (!isReplaying && !input_handler::isPaused() && p2pEnabled_)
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

        if (!input_handler::isPaused() || isReplaying)
        {
            queueReplayAction(events::ReplayAction::Snapshot, static_cast<std::uint64_t>(frame));
        }

        simulation_.eventManager().process();

        auto& entities = simulation_.world().entities();

        Entity* cameraTarget = localPlayer_;
        if (!cameraTarget)
        {
            for (auto& entity : entities)
            {
                if (entity.isControllable())
                {
                    cameraTarget = &entity;
                    break;
                }
            }
        }

        if (cameraTarget)
        {
            auto entityWorldRect = [](const Entity& entity) {
                SDL_FRect rect{entity.getX(), entity.getY(),
                               entity.getWidth() * entity.getScale(),
                               entity.getHeight() * entity.getScale()};

                if (const SDL_FRect* renderBounds = entity.component<SDL_FRect>("render_bounds"))
                {
                    rect = *renderBounds;
                }
                else if (const SDL_FRect* boundsComp = entity.component<SDL_FRect>("bounds"))
                {
                    rect.w = boundsComp->w * entity.getScale();
                    rect.h = boundsComp->h * entity.getScale();
                }

                return rect;
            };

            int worldWidth = camera.width;
            int worldHeight = camera.height;

            for (const auto& entity : entities)
            {
                const SDL_FRect rect = entityWorldRect(entity);
                const float entityRight = rect.x + rect.w;
                const float entityBottom = rect.y + rect.h;

                worldWidth = std::max(worldWidth, static_cast<int>(std::ceil(entityRight)));
                worldHeight = std::max(worldHeight, static_cast<int>(std::ceil(entityBottom)));
            }

            const float targetRight = cameraTarget->getX() + static_cast<float>(camera.width);
            const float targetBottom = cameraTarget->getY() + static_cast<float>(camera.height);
            worldWidth = std::max(worldWidth, static_cast<int>(std::ceil(targetRight)));
            worldHeight = std::max(worldHeight, static_cast<int>(std::ceil(targetBottom)));

            camera.update(*cameraTarget, worldWidth, worldHeight);
        }

        renderSystem_.render(entities, input_handler::isPaused(), camera);
        bullet::render(renderer_, static_cast<float>(camera.positionX), static_cast<float>(camera.positionY));
        SDL_RenderPresent(renderer_);

        if (!didStep)
        {
            SDL_Delay(1);
        }
    }

    input_handler::setReplayRecorder(nullptr);
    simulation_.eventManager().unsubscribe(replayHandlerId);
}

void Engine::cleanup()
{
    for (auto &e : simulation_.world().entities())
    {
        if (SDL_Texture *tex = e.getTexture())
        {
            SDL_DestroyTexture(tex);
        }
    }
    bullet::shutdown();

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
