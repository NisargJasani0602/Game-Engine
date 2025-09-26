#include "event_bus.h"

void EventBus::subscribe(EventType type, Listener listener)
{
    listeners_[type].push_back(std::move(listener));
}

void EventBus::emit(EventType type, Entity& a, Entity& b) const
{
    auto it = listeners_.find(type);
    if (it == listeners_.end())
    {
        return;
    }

    for (const auto& listener : it->second)
    {
        listener(a, b);
    }
}

