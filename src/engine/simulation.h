#pragma once

#include <cstdint>
#include <vector>

#include "world.h"
#include "physics.h"
#include "collision.h"
#include "animation_system.h"
#include "path_system.h"
#include "event_bus.h"
#include "command_queue.h"
#include "snapshot.h"

class Simulation
{
public:
    Simulation();

    World& world();
    const World& world() const;

    EventBus& eventBus();
    PhysicsSystem& physics();
    CommandQueue& commandQueue();
    Entity* addEntity(const Entity& entity);

    void update(double fixedStepSeconds, std::uint64_t frame, bool paused);
    SimulationSnapshot snapshot(std::uint64_t frame) const;

private:
    World world_;
    PhysicsSystem& physicsSystem_;
    CollisionSystem collisionSystem_;
    AnimationSystem animationSystem_;
    PathSystem pathSystem_;
    EventBus eventBus_;
    CommandQueue commandQueue_;
};
