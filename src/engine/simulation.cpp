#include "simulation.h"

#include <algorithm>
#include <cstdint>
#include "animation_config.h"

namespace
{
constexpr float kCommandMoveSpeed = 300.0f;
constexpr float kCommandJumpImpulse = 800.0f;
constexpr float kEnemyHitFlashSeconds = 0.25f;
constexpr float kEnemyDieDurationSeconds = 1.0f;
constexpr float kAttackDurationSeconds = 0.35f;
constexpr float kAttackHitboxExpandX = 25.0f;
constexpr float kAttackHitboxExpandY = 10.0f;

void updateEnemyEffectTimers(std::vector<Entity>& entities, float dt)
{
    if (dt <= 0.0f)
    {
        return;
    }

    for (auto& entity : entities)
    {
        if (auto* timer = entity.component<float>("enemy_hit_timer"))
        {
            if (*timer > 0.0f)
            {
                *timer = std::max(0.0f, *timer - dt);
                if (*timer <= 0.0f)
                {
                    if (auto* active = entity.component<bool>("enemy_hit_active"))
                    {
                        *active = false;
                    }
                    else
                    {
                        entity.setComponent("enemy_hit_active", false);
                    }
                }
            }
        }

        float* dieTimer = entity.component<float>("enemy_die_timer");
        const bool* dieActiveComp = entity.component<bool>("enemy_die_active");
        const bool dieActive = dieActiveComp && *dieActiveComp;
        if (dieTimer && dieActive)
        {
            const float remainingBefore = *dieTimer;
            const float remainingAfter = std::max(0.0f, remainingBefore - dt);
            *dieTimer = remainingAfter;

            float dieDuration = kEnemyDieDurationSeconds;
            if (const float* durationComp = entity.component<float>("enemy_die_duration"))
            {
                dieDuration = *durationComp;
            }
            if (dieDuration <= 0.0f)
            {
                dieDuration = kEnemyDieDurationSeconds;
            }

            float progress = 1.0f;
            if (dieDuration > 0.0f)
            {
                const float elapsed = dieDuration - remainingAfter;
                progress = std::clamp(elapsed / dieDuration, 0.0f, 1.0f);
            }

            std::uint32_t dieCols = 1;
            if (const auto* colsComp = entity.component<std::uint32_t>("enemy_die_cols"))
            {
                dieCols = std::max<std::uint32_t>(1, *colsComp);
            }
            std::uint32_t dieRows = 1;
            if (const auto* rowsComp = entity.component<std::uint32_t>("enemy_die_rows"))
            {
                dieRows = std::max<std::uint32_t>(1, *rowsComp);
            }
            std::uint32_t totalFrames = dieCols * dieRows;
            if (totalFrames == 0)
            {
                totalFrames = 1;
            }
            std::uint32_t frameIndex = static_cast<std::uint32_t>(progress * static_cast<float>(totalFrames));
            if (frameIndex >= totalFrames)
            {
                frameIndex = totalFrames - 1;
            }
            entity.setComponent("enemy_die_frame", frameIndex);

            if (remainingAfter <= 0.0f)
            {
                entity.setDisabled(true);
                entity.isCollidable(false);
                entity.setEnemy(false);
            }
        }
    }
}

SDL_FRect scaledBounds(const Entity& entity)
{
    float scale = entity.getScale();
    if (const float* compScale = entity.component<float>("scale"))
    {
        scale = *compScale;
    }
    if (const SDL_FRect* bounds = entity.component<SDL_FRect>("bounds"))
    {
        return SDL_FRect{bounds->x, bounds->y, bounds->w * scale, bounds->h * scale};
    }
    return SDL_FRect{entity.getX(), entity.getY(), entity.getWidth() * scale, entity.getHeight() * scale};
}

SDL_FRect expandRect(const SDL_FRect& rect, float expandX, float expandY)
{
    return SDL_FRect{
        rect.x - expandX,
        rect.y - expandY,
        rect.w + expandX * 2.0f,
        rect.h + expandY * 2.0f
    };
}

bool rectsOverlap(const SDL_FRect& a, const SDL_FRect& b)
{
    return !(a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y);
}

void applyAuthorityAttackHit(Simulation& sim, Entity& attacker)
{
    const auto* attackIdComp = attacker.component<std::uint32_t>("attack_sequence_active");
    if (!attackIdComp || *attackIdComp == 0)
    {
        return;
    }

    const SDL_FRect attackRect = expandRect(scaledBounds(attacker), kAttackHitboxExpandX, kAttackHitboxExpandY);
    for (auto& candidate : sim.world().entities())
    {
        if (&candidate == &attacker || candidate.isDisabled() || !candidate.isEnemy())
        {
            continue;
        }

        if (!rectsOverlap(attackRect, scaledBounds(candidate)))
        {
            continue;
        }

        if (const auto* lastHit = candidate.component<std::uint32_t>("enemy_last_hit_attack_id"))
        {
            if (*lastHit == *attackIdComp)
            {
                continue;
            }
        }

        candidate.setComponent("enemy_last_hit_attack_id", *attackIdComp);
        sim.eventBus().emit(EventBus::EventType::PlayerAttackEnemy, attacker, candidate);
        break;
    }
}

void beginAuthorityAttack(Simulation& sim, Entity& player)
{
    float attackTimer = 0.0f;
    if (const float* timer = player.component<float>("attack_timer"))
    {
        attackTimer = *timer;
    }
    if (attackTimer > 0.0f)
    {
        return;
    }

    player.setComponent("attack_timer", kAttackDurationSeconds);
    std::uint32_t sequence = 1;
    if (const auto* counter = player.component<std::uint32_t>("attack_sequence_counter"))
    {
        sequence = *counter + 1;
    }
    player.setComponent("attack_sequence_counter", sequence);
    player.setComponent("attack_sequence_active", sequence);
    player.setComponent("anim_state", 2);
    applyAnimationConfig(player, "anim_attack");
    applyAuthorityAttackHit(sim, player);
}

void updateAuthorityAttackTimers(Simulation& sim, float dt)
{
    if (dt <= 0.0f)
    {
        return;
    }

    for (auto& entity : sim.world().entities())
    {
        if (!entity.isControllable() || entity.isDisabled())
        {
            continue;
        }

        auto* timerComp = entity.component<float>("attack_timer");
        if (!timerComp || *timerComp <= 0.0f)
        {
            continue;
        }

        applyAuthorityAttackHit(sim, entity);
        *timerComp = std::max(0.0f, *timerComp - dt);
        if (*timerComp <= 0.0f)
        {
            entity.setComponent("attack_sequence_active", static_cast<std::uint32_t>(0));
        }
        else
        {
            entity.setComponent("attack_timer", *timerComp);
        }
    }
}
}

Simulation::Simulation()
    : physicsSystem_(Physics::system())
{
    eventBus_.subscribe(EventBus::EventType::PlayerHitEnemy,
                        [](Entity& player, Entity& enemy) {
                            (void)player;
                            (void)enemy;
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

    eventBus_.subscribe(EventBus::EventType::PlayerAttackEnemy,
                        [](Entity& player, Entity& enemy) {
                            (void)player;

                            const bool* isDyingComp = enemy.component<bool>("enemy_die_active");
                            if (isDyingComp && *isDyingComp)
                            {
                                return;
                            }

                            std::uint32_t hitCount = 0;
                            if (const auto* existingCount = enemy.component<std::uint32_t>("enemy_hit_count"))
                            {
                                hitCount = *existingCount;
                            }
                            ++hitCount;
                            enemy.setComponent("enemy_hit_count", hitCount);

                            if (hitCount >= 6)
                            {
                                enemy.setComponent("enemy_hit_active", false);
                                enemy.setComponent("enemy_hit_timer", 0.0f);
                                enemy.setComponent("enemy_die_active", true);
                                float dieDuration = kEnemyDieDurationSeconds;
                                if (const float* durationComp = enemy.component<float>("enemy_die_duration"))
                                {
                                    dieDuration = *durationComp > 0.0f ? *durationComp : kEnemyDieDurationSeconds;
                                }
                                enemy.setComponent("enemy_die_timer", dieDuration);
                                enemy.setComponent("enemy_die_frame", static_cast<std::uint32_t>(0));
                                enemy.isCollidable(false);
                                enemy.setEnemy(false);
                            }
                            else
                            {
                                enemy.setComponent("enemy_hit_active", true);
                                enemy.setComponent("enemy_hit_timer", kEnemyHitFlashSeconds);
                            }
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
    updateEnemyEffectTimers(world_.entities(), fixedStep);
    if (mode_ == Mode::Authority)
    {
        updateAuthorityAttackTimers(*this, fixedStep);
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
    if (command.input.attackPressed)
    {
        beginAuthorityAttack(*this, *entity);
    }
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

            bool appliedAttackAnim = false;
            if (playerState.attackActive)
            {
                entity->setComponent("attack_timer", playerState.attackTimer);
                entity->setComponent("attack_sequence_active", static_cast<std::uint32_t>(1));
                int currentState = 0;
                if (auto* animState = entity->component<int>("anim_state"))
                {
                    currentState = *animState;
                }
                if (currentState != 2)
                {
                    entity->setComponent("anim_state", 2);
                    applyAnimationConfig(*entity, "anim_attack");
                }
                appliedAttackAnim = true;
            }
            else
            {
                entity->setComponent("attack_sequence_active", static_cast<std::uint32_t>(0));
                entity->setComponent("attack_timer", 0.0f);
            }

            if (!appliedAttackAnim)
            {
                const float speedSquared = (playerState.vx * playerState.vx) + (playerState.vy * playerState.vy);
                const bool shouldMove = speedSquared > 1.0f || playerState.jumping || playerState.moveIntent;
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

        if (entity->hasComponent("enemy_hit_count") || envState.enemyHitCount != 0)
        {
            entity->setComponent("enemy_hit_count", envState.enemyHitCount);
        }
        if (entity->hasComponent("enemy_hit_active") || envState.enemyHitActive)
        {
            entity->setComponent("enemy_hit_active", envState.enemyHitActive);
        }
        if (entity->hasComponent("enemy_hit_timer") || envState.enemyHitTimer != 0.0f)
        {
            entity->setComponent("enemy_hit_timer", envState.enemyHitTimer);
        }
        if (entity->hasComponent("enemy_die_active") || envState.enemyDieActive)
        {
            entity->setComponent("enemy_die_active", envState.enemyDieActive);
        }
        if (entity->hasComponent("enemy_die_timer") || envState.enemyDieTimer != 0.0f)
        {
            entity->setComponent("enemy_die_timer", envState.enemyDieTimer);
        }
        if (entity->hasComponent("enemy_die_duration") || envState.enemyDieDuration != 0.0f)
        {
            entity->setComponent("enemy_die_duration", envState.enemyDieDuration);
        }
        if (entity->hasComponent("enemy_die_frame") || envState.enemyDieFrame != 0)
        {
            entity->setComponent("enemy_die_frame", envState.enemyDieFrame);
        }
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
                if (const float* attackTimer = entity.component<float>("attack_timer"))
                {
                    ps.attackTimer = *attackTimer;
                    ps.attackActive = *attackTimer > 0.0f;
                }
                if (!ps.attackActive)
                {
                    if (const auto* attackSeq = entity.component<std::uint32_t>("attack_sequence_active"))
                    {
                        ps.attackActive = *attackSeq != 0;
                    }
                }
                ps.moveIntent = entity.getInputCommand().moveIntent;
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
            if (const auto* hitCount = entity.component<std::uint32_t>("enemy_hit_count"))
            {
                es.enemyHitCount = *hitCount;
            }
            if (const auto* hitActive = entity.component<bool>("enemy_hit_active"))
            {
                es.enemyHitActive = *hitActive;
            }
            if (const auto* hitTimer = entity.component<float>("enemy_hit_timer"))
            {
                es.enemyHitTimer = *hitTimer;
            }
            if (const auto* dieActive = entity.component<bool>("enemy_die_active"))
            {
                es.enemyDieActive = *dieActive;
            }
            if (const auto* dieTimer = entity.component<float>("enemy_die_timer"))
            {
                es.enemyDieTimer = *dieTimer;
            }
            if (const auto* dieDuration = entity.component<float>("enemy_die_duration"))
            {
                es.enemyDieDuration = *dieDuration;
            }
            if (const auto* dieFrame = entity.component<std::uint32_t>("enemy_die_frame"))
            {
                es.enemyDieFrame = *dieFrame;
            }
            snap.environment.push_back(es);
        }
    }

    snap.disconnectedPlayers = disconnectedPlayers_;
    disconnectedPlayers_.clear();

    return snap;
}
