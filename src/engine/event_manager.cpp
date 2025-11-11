#include "event_manager.h"

#include <algorithm>
#include <utility>

#include "time/timeline.h"

namespace events
{

EventManager::EventManager(loopy::time::Timeline* timeline)
    : timeline_(timeline)
{
}

void EventManager::setTimeline(loopy::time::Timeline* timeline)
{
    timeline_ = timeline;
}

bool EventManager::EventCompare::operator()(const QueuedEvent& lhs, const QueuedEvent& rhs) const
{
    if (lhs.priority != rhs.priority)
    {
        return static_cast<int>(lhs.priority) < static_cast<int>(rhs.priority);
    }
    if (lhs.timestamp != rhs.timestamp)
    {
        return lhs.timestamp > rhs.timestamp;
    }
    return lhs.sequence > rhs.sequence;
}

EventManager::HandlerId EventManager::subscribeImpl(EventType type,
                                                    std::function<void(const EventPayload&)> handler,
                                                    EventPriority minPriority)
{
    if (!handler)
    {
        return 0;
    }

    std::lock_guard<std::mutex> lock(handlerMutex_);
    const HandlerId id = nextHandlerId_++;
    handlers_[type].push_back(HandlerRecord{ id, minPriority, std::move(handler) });
    return id;
}

void EventManager::unsubscribe(HandlerId id)
{
    if (id == 0)
    {
        return;
    }

    std::lock_guard<std::mutex> lock(handlerMutex_);
    for (auto& [type, list] : handlers_)
    {
        (void)type;
        list.erase(std::remove_if(list.begin(), list.end(),
                                  [id](const HandlerRecord& record) { return record.id == id; }),
                   list.end());
    }
}

void EventManager::queueImpl(std::unique_ptr<EventPayload> payload,
                             EventPriority priority)
{
    if (!payload)
    {
        return;
    }

    const double timestamp = timeline_ ? timeline_->totalTimeSeconds() : 0.0;
    payload->metadata().timestamp = timestamp;
    payload->metadata().priority = priority;

    auto shared = std::shared_ptr<EventPayload>(std::move(payload));
    std::lock_guard<std::mutex> lock(queueMutex_);
    queue_.push(QueuedEvent{ priority, timestamp, sequenceCounter_++, shared });
}

void EventManager::process(std::size_t maxCount)
{
    std::size_t processed = 0;
    while (true)
    {
        std::shared_ptr<EventPayload> payload;
        {
            std::lock_guard<std::mutex> lock(queueMutex_);
            if (queue_.empty() || (maxCount != 0 && processed >= maxCount))
            {
                break;
            }

            payload = queue_.top().payload;
            queue_.pop();
        }

        if (!payload)
        {
            continue;
        }

        dispatch(*payload);
        ++processed;
    }
}

void EventManager::dispatch(const EventPayload& payload)
{
    std::vector<std::function<void(const EventPayload&)>> callbacks;
    {
        std::lock_guard<std::mutex> lock(handlerMutex_);
        auto it = handlers_.find(payload.type());
        if (it != handlers_.end())
        {
            for (const auto& record : it->second)
            {
                if (static_cast<int>(payload.metadata().priority) >= static_cast<int>(record.minPriority))
                {
                    callbacks.push_back(record.callback);
                }
            }
        }
    }

    for (const auto& cb : callbacks)
    {
        if (cb)
        {
            cb(payload);
        }
    }
}

}
