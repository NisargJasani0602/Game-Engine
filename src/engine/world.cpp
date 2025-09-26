#include "world.h"

Entity* World::addEntity(const Entity& entity)
{
    entities_.push_back(entity);
    return &entities_.back();
}

World::EntityContainer& World::entities()
{
    return entities_;
}

const World::EntityContainer& World::entities() const
{
    return entities_;
}

void World::clear()
{
    entities_.clear();
}

