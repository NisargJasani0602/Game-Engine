#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>
#include <functional>
#include <functional>
#include <SDL3/SDL.h>
#include "world.h"
#include "physics.h"
#include "collision.h"
#include "animation_system.h"
#include "path_system.h"
#include "event_manager.h"
#include "command_queue.h"
#include "snapshot.h"

class Simulation
{
public:
    enum class Mode
    {
        Authority,
        Replica
    };

    Simulation();

    World& world();
    const World& world() const;

    events::EventManager& eventManager();
    const events::EventManager& eventManager() const;
    PhysicsSystem& physics();
    CommandQueue& commandQueue();
    Entity* addEntity(const Entity& entity);

    void update(double fixedStepSeconds, std::uint64_t frame, bool paused);
    // SimulationSnapshot snapshot(std::uint64_t frame) const;
     SimulationSnapshot snapshot(std::uint64_t frame, bool includePlayers = true) const;
    void applySnapshot(const SimulationSnapshot& snapshot, bool includePlayers);

    PlayerId registerPlayer(Entity* entity, PlayerId preferred = {});
    Entity* entityForPlayer(PlayerId id);
    PlayerId playerForEntity(World::EntityId id) const;
    void removePlayer(PlayerId id);
    void setMode(Mode mode);
    Mode mode() const;
    void setRemotePlayerFactory(std::function<Entity*(PlayerId)> factory);
    void setLocalPlayerId(PlayerId id);
    PlayerId localPlayerId() const;
    void setCheckpointSpawn(float x, float y);
    SDL_FPoint checkpointSpawn() const;
    void setApplyLocalSnapshots(bool enable);
    bool applyLocalSnapshots() const;

private:
    World world_;
    PhysicsSystem& physicsSystem_;
    CollisionSystem collisionSystem_;
    AnimationSystem animationSystem_;
    PathSystem pathSystem_;
    mutable events::EventManager eventManager_;
    CommandQueue commandQueue_;
    std::unordered_map<std::uint32_t, World::EntityId> playerToEntity_;
    std::unordered_map<World::EntityId, PlayerId> entityToPlayer_;
    std::uint32_t nextPlayerId_ = 1;
    mutable std::vector<PlayerId> disconnectedPlayers_;
    mutable std::vector<events::NetworkEventPacket> pendingNetworkEvents_;

    Entity* ensureEntityForPlayer(PlayerId id);
    Mode mode_ = Mode::Authority;
    std::function<Entity*(PlayerId)> remotePlayerFactory_;
    PlayerId localPlayerId_{};
    SDL_FPoint checkpointSpawn_{500.0f, -100.0f};
    bool applyLocalSnapshots_ = false;

    void applyCommand(const PlayerCommand& command);
    bool handleInputEvent(const events::InputEvent& evt);
    void queueSpawnEvent(const Entity& entity);
};
