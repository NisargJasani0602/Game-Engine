#include "engine.h"

#include "time/timeline.h"
#include "../input.h"
#include "../input_handler.h"
#include <utility>

Engine::Engine()
    : window_(nullptr)
    , renderer_(nullptr)
    , renderSystem_(nullptr)
{}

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
    // Initialize logical render size baseline and default scaling mode (delegated)
    scaler_.init(window_, renderer_, width, height, simulation_.world().entities());
    // Register scaling controller with input to handle key toggles
    input_handler::setScalingController(&scaler_, renderer_, &simulation_.world().entities());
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
            // Forward discrete events (mouse, keydown) to input module
            input_handler::handleEvent(event);
        }

        // Detect input snapshot even if we don't advance the simulation this iteration
        input::detect();
        input_handler::handleInput();

        const double fixedStep = static_cast<double>(simulation_.physics().fixedDelta());

        bool didStep = false;
        while (accumulator >= fixedStep)
        {
            accumulator -= fixedStep;
            ++frame;
            didStep = true;

            simulation_.update(fixedStep, frame, input_handler::isPaused());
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
