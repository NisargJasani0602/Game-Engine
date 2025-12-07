#include "simulation.h"

#include <algorithm>
#include <utility>
#include "animation_config.h"
#include "../game/bullet_system.h"

namespace
{
constexpr float kCommandMoveSpeed = 300.0f;
constexpr float kCommandJumpImpulse = 800.0f;
constexpr float kCommandDashSpeed = 950.0f;
constexpr float kDashDurationSeconds = 0.18f;
constexpr const char* kDashTimerKey = "dash_timer";
constexpr const char* kDashDirectionKey = "dash_direction";
constexpr const char* kDodgeAnimFramesKey = "dodge_anim_frames";
constexpr const char* kBaseScaleKey = "base_scale";
constexpr const char* kBaseFrameHeightKey = "base_frame_height";

std::uint8_t encodeInputBits(const Entity::InputCommand& cmd)
{
    std::uint8_t bits = 0;
    bits |= cmd.moveLeft ? (1 << 0) : 0;
    bits |= cmd.moveRight ? (1 << 1) : 0;
    bits |= cmd.moveUp ? (1 << 2) : 0;
    bits |= cmd.moveDown ? (1 << 3) : 0;
    bits |= cmd.jumpPressed ? (1 << 4) : 0;
    return bits;
}

Entity::InputCommand decodeInputBits(std::uint8_t bits)
{
    Entity::InputCommand cmd;
    cmd.moveLeft = (bits & (1 << 0)) != 0;
    cmd.moveRight = (bits & (1 << 1)) != 0;
    cmd.moveUp = (bits & (1 << 2)) != 0;
    cmd.moveDown = (bits & (1 << 3)) != 0;
    cmd.jumpPressed = (bits & (1 << 4)) != 0;
    return cmd;
}
}

Simulation::Simulation()
    : physicsSystem_(Physics::system())
{
    eventManager_.subscribe<events::CollisionEvent>(
        [this](const events::CollisionEvent& evt) {
            Entity* mover = world_.getEntity(evt.subjectId);
            Entity* other = world_.getEntity(evt.otherId);
            if (!mover)
            {
                return;
            }

            if (evt.otherIsEnemy && mover->isControllable())
            {
                events::DeathEvent death;
                death.victimId = evt.subjectId;
                death.killerId = evt.otherId;
                death.owner = playerForEntity(evt.subjectId);
                death.cause = events::DeathCause::EnemyCollision;
                eventManager_.queue(std::move(death), events::EventPriority::Critical);
            }

            if (evt.otherIsPlatform && mover->isControllable())
            {
                mover->setJumping(false);
            }

            if (evt.triggeredCheckpoint && mover->isControllable() && other)
            {
                if (localPlayerId_.value != 0)
                {
                    const PlayerId owner = playerForEntity(evt.subjectId);
                    if (owner.value != 0 && owner.value != localPlayerId_.value)
                    {
                        return;
                    }
                }

                const float checkpointScale = other->getScale();
                const float checkpointWidth = other->getWidth() * checkpointScale;

                const float playerScale = mover->getScale();
                const float playerWidth = mover->getWidth() * playerScale;
                const float playerHeight = mover->getHeight() * playerScale;

                const float spawnOffsetX = std::max(0.0f, (checkpointWidth - playerWidth) * 0.5f);
                const float spawnX = other->getX() + spawnOffsetX;
                const float spawnY = other->getY() - playerHeight - 4.0f;

                setCheckpointSpawn(spawnX, spawnY);
            }
        },
        events::EventPriority::High);

    eventManager_.subscribe<events::DeathEvent>(
        [this](const events::DeathEvent& evt) {
            Entity* victim = world_.getEntity(evt.victimId);
            if (!victim && evt.owner.value != 0)
            {
                victim = entityForPlayer(evt.owner);
            }
            if (!victim)
            {
                return;
            }
            victim->setReset(true);
        },
        events::EventPriority::Low);

    eventManager_.subscribe<events::InputEvent>(
        [this](const events::InputEvent& evt) {
            if (mode_ == Mode::Authority)
            {
                return;
            }
            handleInputEvent(evt);
        },
        events::EventPriority::Low);

    eventManager_.subscribe<events::InputChordEvent>(
        [this](const events::InputChordEvent& evt) {
            if (mode_ == Mode::Authority)
            {
                return;
            }

            Entity* entity = nullptr;
            if (evt.entityId != World::InvalidId)
            {
                entity = world_.getEntity(evt.entityId);
            }
            if (!entity && evt.playerId.value != 0)
            {
                entity = entityForPlayer(evt.playerId);
            }
            if (!entity)
            {
                return;
            }

            float dir = 0.0f;
            if (evt.chordName == "DashLeft")
            {
                dir = -1.0f;
            }
            else if (evt.chordName == "DashRight")
            {
                dir = 1.0f;
            }
            else if (evt.chordName == "TurboFire")
            {
                int cols = 9;
                int delay = 6;
                if (const int* c = entity->component<int>("anim_dodge_cols"))
                {
                    cols = *c;
                }
                if (const int* d = entity->component<int>("anim_dodge_delay"))
                {
                    delay = *d;
                }
                const int totalFrames = std::max(1, cols * delay);
                entity->setComponent(kDodgeAnimFramesKey, totalFrames);
                entity->setComponent("anim_state", 2);
                applyAnimationConfig(*entity, "anim_dodge");
                if (const float* baseHeight = entity->component<float>(kBaseFrameHeightKey))
                {
                    const float currHeight = entity->getHeight();
                    float baseScale = 1.0f;
                    if (const float* bs = entity->component<float>(kBaseScaleKey))
                    {
                        baseScale = *bs;
                    }
                    if (currHeight > 0.0f)
                    {
                        const float targetHeight = (*baseHeight) * baseScale;
                        const float scaled = targetHeight / currHeight;
                        entity->setScale(scaled);
                    }
                }
                return;
            }
            else
            {
                return;
            }

            entity->setComponent(kDashTimerKey, kDashDurationSeconds);
            entity->setComponent(kDashDirectionKey, dir);
        },
        events::EventPriority::Low);
}

World& Simulation::world()
{
    return world_;
}

const World& Simulation::world() const
{
    return world_;
}

events::EventManager& Simulation::eventManager()
{
    return eventManager_;
}

const events::EventManager& Simulation::eventManager() const
{
    return eventManager_;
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

    if (Entity* resolved = world_.getEntity(entityId))
    {
        queueSpawnEvent(*resolved);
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

PlayerId Simulation::playerForEntity(World::EntityId id) const
{
    if (id == World::InvalidId)
    {
        return {};
    }

    auto it = entityToPlayer_.find(id);
    if (it != entityToPlayer_.end())
    {
        return it->second;
    }
    return {};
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

void Simulation::queueSpawnEvent(const Entity& entity)
{
    const World::EntityId entityId = world_.idForEntity(&entity);
    if (entityId == World::InvalidId)
    {
        return;
    }

    events::SpawnEvent spawn;
    spawn.entityId = entityId;
    spawn.owner = playerForEntity(entityId);
    spawn.x = entity.getX();
    spawn.y = entity.getY();
    const auto priority = (mode_ == Mode::Authority)
                              ? events::EventPriority::High
                              : events::EventPriority::Low;
    eventManager_.queue(std::move(spawn), priority);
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
            queueSpawnEvent(e);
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
        if (float* dashTimer = e.component<float>(kDashTimerKey))
        {
            *dashTimer = std::max(0.0f, *dashTimer - fixedStep);
            if (*dashTimer <= 0.0f)
            {
                e.removeComponent(kDashTimerKey);
                e.removeComponent(kDashDirectionKey);
            }
        }
        if (int* dodgeFrames = e.component<int>(kDodgeAnimFramesKey))
        {
            if (*dodgeFrames > 0)
            {
                --(*dodgeFrames);
            }
            if (*dodgeFrames <= 0)
            {
                e.removeComponent(kDodgeAnimFramesKey);
            }
        }
    }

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
        collisionSystem_.resolve(e, world_, world_.entities(),
                                 target.x, target.y,
                                 target.vx, target.vy,
                                 &eventManager_);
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

    events::InputEvent inputEvent;
    inputEvent.entityId = world_.idForEntity(entity);
    inputEvent.playerId = command.playerId;
    inputEvent.command = command.input;
    inputEvent.frame = command.frame;
    inputEvent.replicated = false;
    eventManager_.queue(std::move(inputEvent), events::EventPriority::Low);

    if (mode_ == Mode::Authority)
    {
        events::NetworkEventPacket packet;
        packet.kind = events::NetworkEventPacket::Kind::InputCommand;
        packet.owner = command.playerId;
        packet.commandBits = encodeInputBits(command.input);
        packet.frame = command.frame;
        pendingNetworkEvents_.push_back(packet);
    }
}

bool Simulation::handleInputEvent(const events::InputEvent& evt)
{
    Entity* entity = nullptr;
    if (evt.entityId != World::InvalidId)
    {
        entity = world_.getEntity(evt.entityId);
    }
    if (!entity && evt.playerId.value != 0)
    {
        entity = entityForPlayer(evt.playerId);
    }
    if (!entity)
    {
        return false;
    }

    entity->setInputCommand(evt.command);

    bool allowMovement = entity->isMovable();
    if (const bool* moveableFlag = entity->component<bool>("moveable"))
    {
        allowMovement = *moveableFlag;
    }

    if (!allowMovement)
    {
        entity->setVelocityX(0.0f);
        if (!entity->getisAffectedByGravity())
        {
            entity->setVelocityY(0.0f);
        }
    }
    else
    {
        float vx = 0.0f;
        if (evt.command.moveLeft && !evt.command.moveRight)
        {
            vx = -kCommandMoveSpeed;
        }
        else if (evt.command.moveRight && !evt.command.moveLeft)
        {
            vx = kCommandMoveSpeed;
        }
        bool dashActive = false;
        float dashDir = 0.0f;
        if (const float* dashTimer = entity->component<float>(kDashTimerKey))
        {
            dashActive = *dashTimer > 0.0f;
            if (const float* dir = entity->component<float>(kDashDirectionKey))
            {
                dashDir = *dir;
            }
        }

        if (dashActive && dashDir != 0.0f)
        {
            entity->setVelocityX(kCommandDashSpeed * dashDir);
        }
        else
        {
            entity->setVelocityX(vx);
        }

        if (!entity->getisAffectedByGravity())
        {
            float vy = 0.0f;
            if (evt.command.moveUp && !evt.command.moveDown)
            {
                vy = -kCommandMoveSpeed;
            }
            else if (evt.command.moveDown && !evt.command.moveUp)
            {
                vy = kCommandMoveSpeed;
            }
            entity->setVelocityY(vy);
        }
        else if (evt.command.jumpPressed && !entity->isJumping())
        {
            entity->setVelocityY(-kCommandJumpImpulse);
            entity->setJumping(true);
        }
    }

    const bool wantsMovement = evt.command.moveLeft || evt.command.moveRight ||
                               evt.command.moveUp || evt.command.moveDown;

    const int* dodgeFrameComp = entity->component<int>(kDodgeAnimFramesKey);
    const bool dodgeActive = dodgeFrameComp && *dodgeFrameComp > 0;

    int desiredAnim = 0;
    if (dodgeActive)
    {
        desiredAnim = 2;
    }
    else
    {
        desiredAnim = wantsMovement ? 1 : 0;
    }
    int currentAnim = 0;
    if (int* comp = entity->component<int>("anim_state"))
    {
        currentAnim = *comp;
    }
    if (desiredAnim != currentAnim)
    {
        entity->setComponent("anim_state", desiredAnim);
        if (desiredAnim != 2)
        {
            if (const float* bs = entity->component<float>(kBaseScaleKey))
            {
                entity->setScale(*bs);
            }
        }
        switch (desiredAnim)
        {
        case 2:
            applyAnimationConfig(*entity, "anim_dodge");
            break;
        case 1:
            applyAnimationConfig(*entity, "anim_move");
            break;
        default:
            applyAnimationConfig(*entity, "anim_idle");
            break;
        }
    }

    return true;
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
            if (playerState.inputBits != 0)
            {
                entity->setInputCommand(decodeInputBits(playerState.inputBits));
            }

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
        else
        {
            if (entity->isDisabled())
            {
                entity->setDisabled(false);
                if (entity->component<bool>("collectible"))
                {
                    entity->isCollidable(true);
                }
            }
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

    for (const auto& packet : snapshot.events)
    {
        if (packet.kind != events::NetworkEventPacket::Kind::InputCommand)
        {
            continue;
        }

        if (packet.owner.value != 0 && packet.owner.value == localPlayerId_.value)
        {
            continue;
        }

        events::InputEvent evt;
        evt.playerId = packet.owner;
        evt.command = decodeInputBits(packet.commandBits);
        evt.frame = packet.frame;
        evt.replicated = true;

        if (packet.owner.value != 0)
        {
            if (Entity* entity = entityForPlayer(packet.owner))
            {
                evt.entityId = world_.idForEntity(entity);
            }
        }

        eventManager_.queue(std::move(evt), events::EventPriority::Low);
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
                ps.inputBits = encodeInputBits(entity.getInputCommand());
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
    snap.events = pendingNetworkEvents_;
    pendingNetworkEvents_.clear();

    return snap;
}
