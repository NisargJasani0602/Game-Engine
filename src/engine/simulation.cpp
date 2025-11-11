#include "simulation.h"

#include <algorithm>
#include "animation_config.h"

namespace
{
constexpr float kCommandMoveSpeed = 300.0f;
constexpr float kCommandJumpImpulse = 800.0f;
}

Simulation::Simulation()
    : physicsSystem_(Physics::system())
{
    eventBus_.subscribe(EventBus::EventType::PlayerHitEnemy,
                        [](Entity& player, Entity& enemy) {
                            (void)enemy;
                            player.setReset(true);
                        });

    eventBus_.subscribe(EventBus::EventType::PlayerOnPlatform,
                        [](Entity& player, Entity& platform) {
                            (void)platform;
                            player.setJumping(false);
                        });
    
    eventBus_.subscribe(EventBus::EventType::PlayerReachedCheckpoint,
        [this](Entity& player, Entity& checkpoint) {
            if (localPlayerId_.value != 0) {
                const World::EntityId playerEntityId = world_.idForEntity(&player);
                auto it = entityToPlayer_.find(playerEntityId);
                if (it != entityToPlayer_.end() && it->second.value != localPlayerId_.value) {
                    return;
                }
            }

            const float checkpointScale = checkpoint.getScale();
            const float checkpointWidth = checkpoint.getWidth() * checkpointScale;

            const float playerScale = player.getScale();
            const float playerWidth = player.getWidth() * playerScale;
            const float playerHeight = player.getHeight() * playerScale;

            const float spawnOffsetX = std::max(0.0f, (checkpointWidth - playerWidth) * 0.5f);
            const float spawnX = checkpoint.getX() + spawnOffsetX;
            const float spawnY = checkpoint.getY() - playerHeight - 4.0f;

            setCheckpointSpawn(spawnX, spawnY);
        });
}

World& Simulation::world()
{
    return world_;
}

const World& Simulation::world() const
{
    return world_;
}

EventBus& Simulation::eventBus()
{
    return eventBus_;
}

PhysicsSystem& Simulation::physics()
{
    return physicsSystem_;
}

CommandQueue& Simulation::commandQueue()
{
    return commandQueue_;
}

Entity* Simulation::addEntity(const Entity& entity)
{
    const World::EntityId id = world_.addEntity(entity);
    return world_.getEntity(id);
}

PlayerId Simulation::registerPlayer(Entity* entity, PlayerId preferred)
{
    if (!entity)
    {
        return {};
    }

    const World::EntityId entityId = world_.idForEntity(entity);
    if (entityId == World::InvalidId)
    {
        return {};
    }

    auto existing = entityToPlayer_.find(entityId);
    if (existing != entityToPlayer_.end())
    {
        return existing->second;
    }

    PlayerId assigned = preferred;
    if (assigned.value == 0)
    {
        do
        {
            assigned.value = nextPlayerId_++;
        }
        while (playerToEntity_.count(assigned.value) != 0);
    }
    else
    {
        nextPlayerId_ = std::max(nextPlayerId_, assigned.value + 1);
    }

    playerToEntity_[assigned.value] = entityId;
    entityToPlayer_[entityId] = assigned;
    if (entity->componentValue("player_id") == nullptr)
    {
        entity->setComponent("player_id", static_cast<std::uint32_t>(assigned.value));
    }
    if (localPlayerId_.value == 0 || assigned.value == localPlayerId_.value)
    {
        checkpointSpawn_.x = entity->getX();
        checkpointSpawn_.y = entity->getY();
    }
    return assigned;
}

Entity* Simulation::entityForPlayer(PlayerId id)
{
    if (id.value == 0)
    {
        return nullptr;
    }

    auto it = playerToEntity_.find(id.value);
    if (it == playerToEntity_.end())
    {
        return nullptr;
    }

    return world_.getEntity(it->second);
}

void Simulation::removePlayer(PlayerId id)
{
    if (id.value == 0)
    {
        return;
    }

    auto it = playerToEntity_.find(id.value);
    if (it == playerToEntity_.end())
    {
        return;
    }

    const World::EntityId entityId = it->second;
    playerToEntity_.erase(it);
    entityToPlayer_.erase(entityId);

    if (Entity* entity = world_.getEntity(entityId))
    {
        entity->setControllable(false);
        entity->setMovable(false);
        entity->isCollidable(false);
        entity->setDisabled(true);
    }

    world_.removeEntity(entityId);

    if (mode_ == Mode::Authority)
    {
        disconnectedPlayers_.push_back(id);
    }

    if (localPlayerId_.value == id.value)
    {
        localPlayerId_ = {};
    }
}

Entity* Simulation::ensureEntityForPlayer(PlayerId id)
{
    if (id.value == 0)
    {
        return nullptr;
    }

    if (Entity* existing = entityForPlayer(id))
    {
        return existing;
    }

    for (auto& entity : world_.entities())
    {
        if (entity.isDisabled() || !entity.isControllable())
        {
            continue;
        }

        const World::EntityId entityId = world_.idForEntity(&entity);
        if (entityId == World::InvalidId)
        {
            continue;
        }

        if (entityToPlayer_.find(entityId) != entityToPlayer_.end())
        {
            continue;
        }

        playerToEntity_[id.value] = entityId;
        entityToPlayer_[entityId] = id;
        nextPlayerId_ = std::max(nextPlayerId_, id.value + 1);
        return &entity;
    }

    if (remotePlayerFactory_)
    {
        if (Entity* created = remotePlayerFactory_(id))
        {
            const World::EntityId entityId = world_.idForEntity(created);
            if (entityId != World::InvalidId)
            {
                playerToEntity_[id.value] = entityId;
                entityToPlayer_[entityId] = id;
                nextPlayerId_ = std::max(nextPlayerId_, id.value + 1);
                return created;
            }
        }
    }

    return nullptr;
}

void Simulation::setMode(Mode mode)
{
    mode_ = mode;
}

Simulation::Mode Simulation::mode() const
{
    return mode_;
}

void Simulation::setRemotePlayerFactory(std::function<Entity*(PlayerId)> factory)
{
    remotePlayerFactory_ = std::move(factory);
}

void Simulation::setLocalPlayerId(PlayerId id)
{
    localPlayerId_ = id;
}

PlayerId Simulation::localPlayerId() const
{
    return localPlayerId_;
}

void Simulation::setApplyLocalSnapshots(bool enable)
{
    applyLocalSnapshots_ = enable;
}

bool Simulation::applyLocalSnapshots() const
{
    return applyLocalSnapshots_;
}

void Simulation::update(double fixedStepSeconds, std::uint64_t frame, bool paused)
{
    if (mode_ == Mode::Authority)
    {
        PlayerCommand command;
        while (commandQueue_.pop(command))
        {
            if (command.type == CommandType::Input)
            {
                applyCommand(command);
            }
        }
    }

    if (paused)
    {
        return;
    }

    for (auto& e : world_.entities())
    {
        if (e.isDisabled())
            continue;

        if (e.isControllable() && e.isReset())
        {
            e.setX(checkpointSpawn_.x);
            e.setY(checkpointSpawn_.y);
            e.setVelocityX(0);
            e.setVelocityY(0);
            e.setReset(false);
        }
    }

    if (mode_ == Mode::Authority)
    {
        animationSystem_.update(world_.entities(), frame);
        pathSystem_.update(world_.entities());
    }
    else
    {
        animationSystem_.update(world_.entities(), frame);
    }

    const float fixedStep = static_cast<float>(fixedStepSeconds);

    for (auto& e : world_.entities())
    {
        if (e.isDisabled())
            continue;

        if (mode_ == Mode::Replica && !e.isControllable())
        {
            continue;
        }

        auto states = physicsSystem_.integrate(e, fixedStep);
        const PhysicsState& target = states.second;
        collisionSystem_.resolve(e, world_.entities(),
                                 target.x, target.y,
                                 target.vx, target.vy,
                                 &eventBus_);
    }
}

void Simulation::applyCommand(const PlayerCommand& command)
{
    if (command.playerId.value == 0)
    {
        return;
    }

    Entity* entity = entityForPlayer(command.playerId);
    if (!entity)
    {
        return;
    }

    entity->setInputCommand(command.input);
    entity->setX(command.x);
    entity->setY(command.y);
    entity->setVelocityX(command.vx);
    entity->setVelocityY(command.vy);
    entity->setJumping(command.jumping);
}

void Simulation::setCheckpointSpawn(float x, float y)
{
    checkpointSpawn_.x = x;
    checkpointSpawn_.y = y;
}

SDL_FPoint Simulation::checkpointSpawn() const
{
    return checkpointSpawn_;
}

void Simulation::applySnapshot(const SimulationSnapshot& snapshot, bool includePlayers)
{
    if (includePlayers)
    {
        for (const auto& playerState : snapshot.players)
        {
            if (playerState.playerId.value == localPlayerId_.value &&
                mode_ == Mode::Replica && !applyLocalSnapshots_)
            {
                continue;
            }

            Entity* entity = ensureEntityForPlayer(playerState.playerId);
            if (!entity)
            {
                continue;
            }

            entity->setX(playerState.x);
            entity->setY(playerState.y);
            entity->setVelocityX(playerState.vx);
            entity->setVelocityY(playerState.vy);
            entity->setJumping(playerState.jumping);
            entity->setScale(playerState.scale);

            const float speedSquared = (playerState.vx * playerState.vx) + (playerState.vy * playerState.vy);
            const bool shouldMove = speedSquared > 1.0f || playerState.jumping;
            if (int* animState = entity->component<int>("anim_state"))
            {
                const int desiredState = shouldMove ? 1 : 0;
                if (*animState != desiredState)
                {
                    entity->setComponent("anim_state", desiredState);
                    if (desiredState == 1)
                    {
                        applyAnimationConfig(*entity, "anim_move");
                    }
                    else
                    {
                        applyAnimationConfig(*entity, "anim_idle");
                    }
                }
            }
        }
    }

    for (const auto& envState : snapshot.environment)
    {
        if (envState.entityId == static_cast<std::uint32_t>(World::InvalidId))
        {
            continue;
        }

        const World::EntityId entityId = static_cast<World::EntityId>(envState.entityId);
        Entity* entity = world_.getEntity(entityId);
        if (!entity)
        {
            continue;
        }

        entity->setX(envState.x);
        entity->setY(envState.y);
        entity->setVelocityX(envState.vx);
        entity->setVelocityY(envState.vy);
        if (envState.disabled)
        {
            entity->setDisabled(true);
            entity->isCollidable(false);
        }
        entity->setScale(envState.scale);
    }

    for (const auto& removedId : snapshot.disconnectedPlayers)
    {
        if (removedId.value == 0)
        {
            continue;
        }
        removePlayer(removedId);
    }
}

SimulationSnapshot Simulation::snapshot(std::uint64_t frame, bool includePlayers) const
{
    SimulationSnapshot snap;
    snap.frame = frame;

    for (const auto& entity : world_.entities())
    {
        const World::EntityId entityId = world_.idForEntity(&entity);

        if (entity.isControllable())
        {
            if (entity.isDisabled())
                continue;

            if (includePlayers)
            {
                PlayerState ps;
                ps.frame = frame;
                auto idIt = entityToPlayer_.find(entityId);
                if (idIt != entityToPlayer_.end())
                {
                    ps.playerId = idIt->second;
                }
                ps.x = entity.getX();
                ps.y = entity.getY();
                ps.vx = entity.getVelocityX();
                ps.vy = entity.getVelocityY();
                ps.jumping = entity.isJumping();
                ps.scale = entity.getScale();
                snap.players.push_back(ps);
            }
        }
        else
        {
            EnvironmentState es;
            es.frame = frame;
            if (entityId != World::InvalidId)
            {
                es.entityId = static_cast<std::uint32_t>(entityId);
            }
            es.x = entity.getX();
            es.y = entity.getY();
            es.vx = entity.getVelocityX();
            es.vy = entity.getVelocityY();
            es.disabled = entity.isDisabled();            
            es.scale = entity.getScale();
            snap.environment.push_back(es);
        }
    }

    snap.disconnectedPlayers = disconnectedPlayers_;
    disconnectedPlayers_.clear();

    return snap;
}
