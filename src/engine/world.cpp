#include "world.h"

namespace
{
constexpr World::EntityId kInvalidId = static_cast<World::EntityId>(-1);
}

World::EntityId World::addEntity(const Entity& entity)
{
    const EntityId id = nextId_++;
    entities_.push_back(entity);
    const std::size_t index = entities_.size() - 1;

    if (idToIndex_.size() <= id)
    {
        idToIndex_.resize(id + 1, kInvalidId);
    }
    idToIndex_[id] = static_cast<EntityId>(index);
    return id;
}

Entity* World::getEntity(EntityId id)
{
    if (id >= idToIndex_.size())
        return nullptr;
    EntityId index = idToIndex_[id];
    if (index == kInvalidId || index >= entities_.size())
        return nullptr;
    return &entities_[index];
}

const Entity* World::getEntity(EntityId id) const
{
    if (id >= idToIndex_.size())
        return nullptr;
    EntityId index = idToIndex_[id];
    if (index == kInvalidId || index >= entities_.size())
        return nullptr;
    return &entities_[index];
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
    idToIndex_.clear();
    nextId_ = 0;
}
