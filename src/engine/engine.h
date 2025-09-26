#ifndef ENGINE_H
#define ENGINE_H

#include "entity.h"
#include "world.h"
#include "physics.h"
#include "render_system.h"
#include "collision.h"
#include "animation_system.h"
#include "path_system.h"
#include "event_bus.h"
#include "scaling.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3_image/SDL_image.h>
#include <iostream>
#include <functional>
#include <vector>

class Engine
{
private:
    SDL_Window *window_;
    SDL_Renderer *renderer_;
    scaling::Controller scaler_; // Rendering scaling controller
    World world_;
    PhysicsSystem& physicsSystem_;
    RenderSystem renderSystem_;
    CollisionSystem collisionSystem_;
    AnimationSystem animationSystem_;
    PathSystem pathSystem_;
    EventBus eventBus_;

public:
    Engine();
    ~Engine();

    bool init(const char* title, int width, int height);
    void run();
    void cleanup();

    Entity* addEntity(const Entity &entity);

    // Expose renderer for texture creation (read-only access)
    SDL_Renderer* getRenderer() const { return renderer_; }

    // Read-only access to entities for collision checks
    const std::vector<Entity>& getEntities() const { return world_.entities(); }
};

#endif
