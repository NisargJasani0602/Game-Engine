#pragma once

#include <cstdint>
#include <vector>

#include "world.h"
#include "physics.h"
#include "collision.h"
#include "animation_system.h"
#include "path_system.h"
#include "event_bus.h"

class Simulation
{
public:
    Simulation();

    World& world();
    const World& world() const;

    EventBus& eventBus();
    PhysicsSystem& physics();

    void update(double fixedStepSeconds, std::uint64_t frame, bool paused);

private:
    World world_;
    PhysicsSystem& physicsSystem_;
    CollisionSystem collisionSystem_;
    AnimationSystem animationSystem_;
    PathSystem pathSystem_;
    EventBus eventBus_;
};

