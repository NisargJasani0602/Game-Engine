#ifndef PHYSICS_H
#define PHYSICS_H

#include "entity.h"

struct PhysicsState
{
    float x;
    float y;
    float vx;
    float vy;
};

class PhysicsSystem {
public:
    PhysicsSystem();

    std::pair<PhysicsState, PhysicsState> integrate(Entity& entity, double deltaSeconds) const;

    void setGravity(float g);
    float gravity() const;
    void setFixedDelta(float dt);
    float fixedDelta() const;

private:
    float gravity_;
    float fixedDelta_;
};

namespace Physics
{
    void setGravity(float g);
    float getGravity();
    void setDeltaTime(float dt);
    float getDeltaTime();
    std::pair<std::pair<float,float>, std::pair<float,float>> applyPhysics(Entity& entity);
    PhysicsSystem& system();
}

#endif 
