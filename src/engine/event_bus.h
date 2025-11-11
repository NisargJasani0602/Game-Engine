#pragma once

#include <functional>
#include <unordered_map>
#include <vector>

#include "entity.h"

class EventBus
{
public:
    enum class EventType
    {
        PlayerHitEnemy,
        PlayerOnPlatform,
        PlayerReachedCheckpoint,
        PlayerAttackEnemy
    };

    using Listener = std::function<void(Entity&, Entity&)>;

    void subscribe(EventType type, Listener listener);
    void emit(EventType type, Entity& a, Entity& b) const;

private:
    std::unordered_map<EventType, std::vector<Listener>> listeners_;
};
