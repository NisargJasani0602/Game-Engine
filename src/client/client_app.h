#pragma once

#include <cstdint>

#include "../engine/simulation.h"
#include "../engine/net_types.h"

namespace client
{

class ClientApp
{
public:
    explicit ClientApp(Simulation& simulation);

    PlayerCommand captureCommand(std::uint64_t nextFrame) const;

private:
    Simulation& simulation_;
};

} // namespace client
