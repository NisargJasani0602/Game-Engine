#include "simulation.h"

#include <algorithm>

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
            e.setX(500);
            e.setY(-100);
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

    Entity* entity = ensureEntityForPlayer(command.playerId);
    if (!entity)
    {
        return;
    }

    entity->setInputCommand(command.input);

    float vx = 0.0f;
    if (command.input.moveLeft && !command.input.moveRight)
    {
        vx = -kCommandMoveSpeed;
    }
    else if (command.input.moveRight && !command.input.moveLeft)
    {
        vx = kCommandMoveSpeed;
    }
    entity->setVelocityX(vx);

    if (!entity->getisAffectedByGravity())
    {
        float vy = 0.0f;
        if (command.input.moveUp && !command.input.moveDown)
        {
            vy = -kCommandMoveSpeed;
        }
        else if (command.input.moveDown && !command.input.moveUp)
        {
            vy = kCommandMoveSpeed;
        }
        entity->setVelocityY(vy);
    }
    else if (command.input.jumpPressed && !entity->isJumping())
    {
        entity->setVelocityY(-kCommandJumpImpulse);
        entity->setJumping(true);
    }
}

SimulationSnapshot Simulation::snapshot(std::uint64_t frame) const
{
    SimulationSnapshot snap;
    snap.frame = frame;

    for (const auto& entity : world_.entities())
    {
        if (entity.isDisabled())
            continue;

        const World::EntityId entityId = world_.idForEntity(&entity);

        if (entity.isControllable())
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
            snap.players.push_back(ps);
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
            snap.environment.push_back(es);
        }
    }

    return snap;
}

void Simulation::applySnapshot(const SimulationSnapshot& snapshot, bool includePlayers)
{
    if (includePlayers)
    {
        for (const auto& playerState : snapshot.players)
        {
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
    }
}
