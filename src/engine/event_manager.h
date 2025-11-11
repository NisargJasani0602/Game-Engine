#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "events.h"

namespace loopy::time
{
class Timeline;
}

namespace events
{

class EventManager
{
public:
    using HandlerId = std::uint64_t;

    explicit EventManager(loopy::time::Timeline* timeline = nullptr);

    void setTimeline(loopy::time::Timeline* timeline);
    loopy::time::Timeline* timeline() const noexcept { return timeline_; }

    template <typename EventT>
    HandlerId subscribe(std::function<void(const EventT&)> handler,
                        EventPriority minPriority = EventPriority::Background);

    void unsubscribe(HandlerId id);

    template <typename EventT>
    void queue(EventT event,
               EventPriority priority = EventPriority::Normal);

    void process(std::size_t maxCount = 0);

private:
    struct HandlerRecord
    {
        HandlerId id = 0;
        EventPriority minPriority = EventPriority::Background;
        std::function<void(const EventPayload&)> callback;
    };

    struct QueuedEvent
    {
        EventPriority priority = EventPriority::Background;
        double timestamp = 0.0;
        std::uint64_t sequence = 0;
        std::shared_ptr<EventPayload> payload;
    };

    struct EventCompare
    {
        bool operator()(const QueuedEvent& lhs, const QueuedEvent& rhs) const;
    };

    HandlerId subscribeImpl(EventType type,
                            std::function<void(const EventPayload&)> handler,
                            EventPriority minPriority);
    void queueImpl(std::unique_ptr<EventPayload> payload,
                   EventPriority priority);
    void dispatch(const EventPayload& payload);

    std::priority_queue<QueuedEvent,
                        std::vector<QueuedEvent>,
                        EventCompare> queue_;
    std::unordered_map<EventType, std::vector<HandlerRecord>> handlers_;
    std::mutex queueMutex_;
    std::mutex handlerMutex_;
    HandlerId nextHandlerId_ = 1;
    std::uint64_t sequenceCounter_ = 0;
    loopy::time::Timeline* timeline_ = nullptr;
};

template <typename EventT>
EventManager::HandlerId EventManager::subscribe(std::function<void(const EventT&)> handler,
                                                EventPriority minPriority)
{
    static_assert(std::is_base_of_v<EventPayload, EventT>, "EventT must inherit from EventPayload");
    if (!handler)
    {
        return 0;
    }

    auto bridge = [cb = std::move(handler)](const EventPayload& payload) {
        cb(static_cast<const EventT&>(payload));
    };
    return subscribeImpl(EventT::kType, std::move(bridge), minPriority);
}

template <typename EventT>
void EventManager::queue(EventT event, EventPriority priority)
{
    static_assert(std::is_base_of_v<EventPayload, EventT>, "EventT must inherit from EventPayload");
    queueImpl(std::make_unique<EventT>(std::move(event)), priority);
}

} // namespace events
