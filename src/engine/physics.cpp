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

    bool movable = e.isMovable();
    if (const bool* movableComp = e.component<bool>("moveable"))
    {
        movable = *movableComp;
    }

    if (!movable)
    {
        e.setComponent("integrated_position", SDL_FPoint{current.x, current.y});
        e.setComponent("integrated_velocity", SDL_FPoint{current.vx, current.vy});
        e.setComponent("integrated_dt", static_cast<float>(deltaSeconds));
        return {current, target};
    }

    float ax = e.getAccelerationX();
    float ay = e.getAccelerationY();

    if (const SDL_FPoint* accelOverride = e.component<SDL_FPoint>("acceleration"))
    {
        ax = accelOverride->x;
        ay = accelOverride->y;
    }

    bool affectedByGravity = e.getisAffectedByGravity();
    if (const bool* gravityFlag = e.component<bool>("affected_by_gravity"))
    {
        affectedByGravity = *gravityFlag;
    }

    float gravityScale = 1.0f;
    if (const float* gravityScaleComp = e.component<float>("gravity_scale"))
    {
        gravityScale = *gravityScaleComp;
    }

    if (affectedByGravity)
    {
        ay += gravity_ * gravityScale;
    }

    const float dt = static_cast<float>(deltaSeconds);
    target.vx += ax * dt;
    target.vy += ay * dt;
    target.x = current.x + target.vx * dt;
    target.y = current.y + target.vy * dt;

    e.setComponent("integrated_position", SDL_FPoint{target.x, target.y});
    e.setComponent("integrated_velocity", SDL_FPoint{target.vx, target.vy});
    e.setComponent("integrated_dt", dt);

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
