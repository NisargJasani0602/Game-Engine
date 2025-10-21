#include "world.h"

World::EntityId World::addEntity(const Entity& entity)
{
    const EntityId id = nextId_++;
    entities_.push_back(entity);
    const std::size_t index = entities_.size() - 1;

    if (idToIndex_.size() <= id)
    {
        idToIndex_.resize(id + 1, InvalidId);
    }
    idToIndex_[id] = static_cast<EntityId>(index);
    indexToId_.push_back(id);
    return id;
}

Entity* World::getEntity(EntityId id)
{
    if (id >= idToIndex_.size())
        return nullptr;
    EntityId index = idToIndex_[id];
    if (index == InvalidId || index >= entities_.size())
        return nullptr;
    return &entities_[index];
}

const Entity* World::getEntity(EntityId id) const
{
    if (id >= idToIndex_.size())
        return nullptr;
    EntityId index = idToIndex_[id];
    if (index == InvalidId || index >= entities_.size())
        return nullptr;
    return &entities_[index];
}

World::EntityId World::idForEntity(const Entity* entity) const
{
    if (!entity || entities_.empty())
    {
        return InvalidId;
    }

    const Entity* begin = entities_.data();
    const Entity* end = begin + entities_.size();
    if (entity < begin || entity >= end)
    {
        return InvalidId;
    }

    const std::size_t index = static_cast<std::size_t>(entity - begin);
    if (index >= indexToId_.size())
    {
        return InvalidId;
    }

    return indexToId_[index];
}

World::EntityContainer& World::entities()
{
    return entities_;
}

const World::EntityContainer& World::entities() const
{
    return entities_;
}

bool World::removeEntity(EntityId id)
{
    if (id >= idToIndex_.size())
        return false;
    EntityId index = idToIndex_[id];
    if (index == InvalidId || index >= entities_.size())
        return false;

    const std::size_t lastIndex = entities_.size() - 1;
    if (index != lastIndex)
    {
        std::swap(entities_[index], entities_[lastIndex]);
        EntityId movedId = indexToId_[lastIndex];
        idToIndex_[movedId] = index;
        indexToId_[index] = movedId;
    }

    entities_.pop_back();
    idToIndex_[id] = InvalidId;
    indexToId_.pop_back();
    return true;
}

void World::clear()
{
    entities_.clear();
    idToIndex_.clear();
    indexToId_.clear();
    nextId_ = 0;
}
