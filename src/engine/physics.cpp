#include "physics.h"

namespace
{
constexpr float kDefaultGravity = 2000.0f;
constexpr float kDefaultFixedDelta = 1.0f / 60.0f;
}

PhysicsSystem::PhysicsSystem()
    : gravity_(kDefaultGravity), fixedDelta_(kDefaultFixedDelta)
{
}

std::pair<PhysicsState, PhysicsState> PhysicsSystem::integrate(Entity& e, double deltaSeconds) const
{
    PhysicsState current{e.getX(), e.getY(), e.getVelocityX(), e.getVelocityY()};
    PhysicsState target = current;

    if (!e.isMovable())
    {
        return {current, target};
    }

    float ax = e.getAccelerationX();
    float ay = e.getAccelerationY();

    if (e.getisAffectedByGravity())
    {
        ay += gravity_;
    }

    const float dt = static_cast<float>(deltaSeconds);
    target.vx += ax * dt;
    target.vy += ay * dt;
    target.x = current.x + target.vx * dt;
    target.y = current.y + target.vy * dt;

    return {current, target};
}

void PhysicsSystem::setGravity(float g)
{
    gravity_ = g;
}

float PhysicsSystem::gravity() const
{
    return gravity_;
}

void PhysicsSystem::setFixedDelta(float dt)
{
    fixedDelta_ = dt;
}

float PhysicsSystem::fixedDelta() const
{
    return fixedDelta_;
}

namespace Physics
{

static PhysicsSystem gSystem;

void setGravity(float g) { gSystem.setGravity(g); }
float getGravity() { return gSystem.gravity(); }
void setDeltaTime(float dt) { gSystem.setFixedDelta(dt); }
float getDeltaTime() { return gSystem.fixedDelta(); }
std::pair<std::pair<float,float>, std::pair<float,float>> applyPhysics(Entity& entity)
{
    auto result = gSystem.integrate(entity, gSystem.fixedDelta());
    return {{result.second.x, result.second.y}, {result.second.vx, result.second.vy}};
}

PhysicsSystem& system()
{
    return gSystem;
}

}
