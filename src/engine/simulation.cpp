#include "simulation.h"

Simulation::Simulation()
    : physicsSystem_(Physics::system())
{
    eventBus_.subscribe(EventBus::EventType::PlayerHitEnemy,
                        [](Entity& player, Entity& enemy) {
                            (void)enemy;
                            player.setReset(true);
                        });

    eventBus_.subscribe(EventBus::EventType::PlayerOnPlatform,
                        [](Entity& player, Entity& platform) {
                            (void)platform;
                            player.setJumping(false);
                        });
}

World& Simulation::world()
{
    return world_;
}

const World& Simulation::world() const
{
    return world_;
}

EventBus& Simulation::eventBus()
{
    return eventBus_;
}

PhysicsSystem& Simulation::physics()
{
    return physicsSystem_;
}

void Simulation::update(double fixedStepSeconds, std::uint64_t frame, bool paused)
{
    if (paused)
    {
        return;
    }

    for (auto& e : world_.entities())
    {
        if (e.isDisabled())
            continue;

        if (e.isControllable() && e.isReset())
        {
            e.setX(500);
            e.setY(-100);
            e.setVelocityX(0);
            e.setVelocityY(0);
            e.setReset(false);
        }
    }

    animationSystem_.update(world_.entities(), frame);
    pathSystem_.update(world_.entities());

    const float fixedStep = static_cast<float>(fixedStepSeconds);

    for (auto& e : world_.entities())
    {
        if (e.isDisabled())
            continue;

        auto states = physicsSystem_.integrate(e, fixedStep);
        const PhysicsState& target = states.second;
        collisionSystem_.resolve(e, world_.entities(),
                                 target.x, target.y,
                                 target.vx, target.vy,
                                 &eventBus_);
    }
}

