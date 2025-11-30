#include "path_system.h"

void PathSystem::update(std::vector<Entity>& entities, bool replicaMode) const
{
    for (auto& e : entities)
    {
        if (e.isDisabled())
        {
            continue;
        }

        bool allowReplicaUpdate = false;
        if (const bool* localFlag = e.component<bool>("client_simulated"))
        {
            allowReplicaUpdate = *localFlag;
        }

        if (replicaMode && !allowReplicaUpdate)
        {
            continue;
        }

        if (e.isControllable() || !e.isMovable() || !e.hasPathVectors())
        {
            continue;
        }

        int updatesRemaining = e.getPathVectorUpdatesRemaining();
        if (updatesRemaining <= 0)
        {
            int nextIndex = e.getNextPathVectorIndex();
            const auto& pathVectors = e.getPathVectors();
            if (pathVectors.empty())
            {
                continue;
            }

            if (nextIndex < 0 || nextIndex >= static_cast<int>(pathVectors.size()))
            {
                nextIndex = 0;
            }

            const auto& pv = pathVectors[nextIndex];
            e.setVelocityX(pv.vx);
            e.setVelocityY(pv.vy);
            e.setNextPathVectorIndex((nextIndex + 1) % pathVectors.size());
            e.setPathVectorUpdatesRemaining(pv.updates);
        }
        else
        {
            e.setPathVectorUpdatesRemaining(updatesRemaining - 1);
        }
    }
}
