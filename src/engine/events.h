#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include "entity.h"
#include "net_types.h"
#include "world.h"

namespace events
{

enum class EventType : std::uint8_t
{
    Collision = 0,
    Death = 1,
    Spawn = 2,
    Input = 3,
    Replay = 4,
    InputChord = 5,
};

enum class EventPriority : std::uint8_t
{
    Background = 0,
    Low = 1,
    Normal = 2,
    High = 3,
    Critical = 4,
};

enum class DeathCause : std::uint8_t
{
    EnemyCollision = 0,
    Unknown = 255,
};

enum class ReplayAction : std::uint8_t
{
    StartRecording = 0,
    StopRecording = 1,
    PlayRecording = 2,
    ReplayComplete = 3,
    Snapshot = 4,
};

struct NetworkEventPacket
{
    enum class Kind : std::uint8_t
    {
        InputCommand = 0,
    };

    Kind kind = Kind::InputCommand;
    PlayerId owner{};
    std::uint8_t commandBits = 0;
    std::uint64_t frame = 0;
};

struct EventMetadata
{
    double timestamp = 0.0;
    EventPriority priority = EventPriority::Background;
};

class EventPayload
{
public:
    virtual ~EventPayload() = default;

    virtual EventType type() const noexcept = 0;
    virtual std::unique_ptr<EventPayload> clone() const = 0;

    const EventMetadata& metadata() const noexcept { return metadata_; }
    EventMetadata& metadata() noexcept { return metadata_; }

protected:
    EventMetadata metadata_;
};

template <typename Derived, EventType TypeValue>
class Event : public EventPayload
{
public:
    static constexpr EventType kType = TypeValue;

    EventType type() const noexcept override { return TypeValue; }

    std::unique_ptr<EventPayload> clone() const override
    {
        return std::make_unique<Derived>(static_cast<const Derived&>(*this));
    }
};

struct CollisionEvent : public Event<CollisionEvent, EventType::Collision>
{
    World::EntityId subjectId = World::InvalidId;
    World::EntityId otherId = World::InvalidId;
    bool otherIsEnemy = false;
    bool otherIsPlatform = false;
    bool triggeredCheckpoint = false;
};

struct DeathEvent : public Event<DeathEvent, EventType::Death>
{
    World::EntityId victimId = World::InvalidId;
    World::EntityId killerId = World::InvalidId;
    PlayerId owner{};
    DeathCause cause = DeathCause::Unknown;
};

struct SpawnEvent : public Event<SpawnEvent, EventType::Spawn>
{
    World::EntityId entityId = World::InvalidId;
    PlayerId owner{};
    float x = 0.0f;
    float y = 0.0f;
};

struct InputEvent : public Event<InputEvent, EventType::Input>
{
    World::EntityId entityId = World::InvalidId;
    PlayerId playerId{};
    Entity::InputCommand command;
    std::uint64_t frame = 0;
    bool replicated = false;
};

struct InputChordEvent : public Event<InputChordEvent, EventType::InputChord>
{
    std::string chordName;
    World::EntityId entityId = World::InvalidId;
    PlayerId playerId{};
    std::uint64_t frame = 0;
    bool replicated = false;
};

struct ReplayEvent : public Event<ReplayEvent, EventType::Replay>
{
    ReplayAction action = ReplayAction::Snapshot;
    std::uint64_t frame = 0;
};

} // namespace events
