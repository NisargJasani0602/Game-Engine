#include "command_queue.h"

void CommandQueue::push(const PlayerCommand& command)
{
    std::lock_guard<std::mutex> lock(mutex_);
    queue_.push(command);
}

bool CommandQueue::pop(PlayerCommand& outCommand)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.empty())
    {
        return false;
    }

    outCommand = queue_.front();
    queue_.pop();
    return true;
}

