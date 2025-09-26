#pragma once

#include <mutex>
#include <queue>

#include "net_types.h"

class CommandQueue
{
public:
    void push(const PlayerCommand& command);
    bool pop(PlayerCommand& outCommand);

private:
    std::mutex mutex_;
    std::queue<PlayerCommand> queue_;
};

