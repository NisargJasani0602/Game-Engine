#pragma once

#include <cstdint>
#include <vector>

#include "simulation.h"
#include "snapshot.h"
#include "time/timeline.h"

class ReplayRecorder
{
public:
    enum class EventType
    {
        StartRecording,
        StopRecording,
        PlayRecording,
        ReplayComplete,
        Snapshot
    };

    struct Event
    {
        EventType type = EventType::Snapshot;
        std::uint64_t frame = 0;
    };

    ReplayRecorder(loopy::time::Timeline* timeline, Simulation& simulation);
    void on_event(const Event& event);

    bool isRecording() const { return is_recording_; }
    bool isReplaying() const { return is_replaying_; }

private:
    struct RecordedEvent
    {
        double offsetSeconds = 0.0;
        SimulationSnapshot snapshot;
    };

    loopy::time::Timeline* timeline_;
    Simulation& simulation_;

    bool is_recording_ = false;
    bool is_replaying_ = false;
    double recording_start_time_ = 0.0;
    double replay_start_time_ = 0.0;
    std::uint64_t recording_start_frame_ = 0;
    std::uint64_t replay_start_frame_ = 0;
    std::uint64_t replay_elapsed_frames_ = 0;
    std::size_t replay_index_ = 0;
    std::uint64_t last_recorded_frame_ = 0;

    std::vector<RecordedEvent> recorded_events_;
    SimulationSnapshot initial_state_;
    SimulationSnapshot final_state_;

    void start_recording(std::uint64_t frame);
    void stop_recording(std::uint64_t frame);
    void play_recording();
    void replay_complete();
    void record_event(const Event& event);
};
