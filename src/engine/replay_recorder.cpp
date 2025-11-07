#include "replay_recorder.h"

#include <iostream>
#include <utility>

namespace
{
double currentTimeSeconds(loopy::time::Timeline* timeline)
{
    return timeline ? timeline->totalTimeSeconds() : 0.0;
}
}

ReplayRecorder::ReplayRecorder(loopy::time::Timeline* timeline, Simulation& simulation)
    : timeline_(timeline)
    , simulation_(simulation)
{
}

void ReplayRecorder::on_event(const Event& event)
{
    switch (event.type)
    {
        case EventType::StartRecording:
            start_recording(event.frame);
            break;
        case EventType::StopRecording:
            stop_recording(event.frame);
            break;
        case EventType::PlayRecording:
            play_recording();
            break;
        case EventType::ReplayComplete:
            replay_complete();
            break;
        case EventType::Snapshot:
            record_event(event);
            break;
    }
}

void ReplayRecorder::start_recording(std::uint64_t frame)
{
    simulation_.setApplyLocalSnapshots(false);
    is_recording_ = true;
    is_replaying_ = false;
    recorded_events_.clear();
    replay_index_ = 0;
    recording_start_time_ = currentTimeSeconds(timeline_);
    recording_start_frame_ = frame;
    replay_start_time_ = 0.0;
    replay_start_frame_ = 0;
    last_recorded_frame_ = frame;
    replay_elapsed_frames_ = 0;

    initial_state_ = simulation_.snapshot(frame, true);
    initial_state_.disconnectedPlayers.clear();
    final_state_ = SimulationSnapshot{};
}

void ReplayRecorder::stop_recording(std::uint64_t frame)
{
    if (!is_recording_)
    {
        return;
    }

    is_recording_ = false;
    const std::uint64_t effectiveFrame = frame != 0 ? frame : last_recorded_frame_;
    last_recorded_frame_ = effectiveFrame;
    final_state_ = simulation_.snapshot(effectiveFrame, true);
    final_state_.disconnectedPlayers.clear();
}

void ReplayRecorder::record_event(const Event& event)
{
    if (is_recording_)
    {
        const std::uint64_t frame = event.frame != 0 ? event.frame : last_recorded_frame_ + 1;
        last_recorded_frame_ = frame;

        RecordedEvent recorded;
        const double now = currentTimeSeconds(timeline_);
        if (!timeline_)
        {
            if (recorded_events_.empty())
            {
                recording_start_frame_ = frame;
            }
            recorded.offsetSeconds = static_cast<double>(frame - recording_start_frame_);
        }
        else
        {
            recorded.offsetSeconds = now - recording_start_time_;
        }
        recorded.snapshot = simulation_.snapshot(frame, true);
        recorded_events_.push_back(std::move(recorded));
    }

    if (!is_replaying_)
    {
        return;
    }

    double elapsed = 0.0;
    if (timeline_)
    {
        const double now = currentTimeSeconds(timeline_);
        elapsed = now - replay_start_time_;
    }
    else
    {
        if (replay_index_ == 0 && replay_start_frame_ == 0)
        {
            replay_start_frame_ = event.frame;
        }
        if (event.frame < replay_start_frame_)
        {
            return;
        }
        const std::uint64_t frameElapsed = event.frame - replay_start_frame_;
        if (frameElapsed > replay_elapsed_frames_)
        {
            replay_elapsed_frames_ = frameElapsed;
        }
        elapsed = static_cast<double>(replay_elapsed_frames_);
        ++replay_elapsed_frames_;
    }

    while (replay_index_ < recorded_events_.size() &&
           recorded_events_[replay_index_].offsetSeconds <= elapsed)
    {
        simulation_.applySnapshot(recorded_events_[replay_index_].snapshot, true);
        ++replay_index_;
    }

    if (replay_index_ >= recorded_events_.size())
    {
        replay_complete();
    }
}

void ReplayRecorder::play_recording()
{
    if (is_recording_)
    {
        std::cerr << "Recording is still running, stop it before replaying it" << std::endl;
        return;
    }

    if (recorded_events_.empty())
    {
        return;
    }

    simulation_.setApplyLocalSnapshots(true);
    is_replaying_ = true;
    replay_index_ = 0;
    replay_start_time_ = currentTimeSeconds(timeline_);
    replay_start_frame_ = 0;
    replay_elapsed_frames_ = 0;

    simulation_.applySnapshot(initial_state_, true);
}

void ReplayRecorder::replay_complete()
{
    if (!is_replaying_)
    {
        return;
    }

    simulation_.setApplyLocalSnapshots(false);
    is_replaying_ = false;
    replay_index_ = recorded_events_.size();
    simulation_.applySnapshot(final_state_, true);
}
