#pragma once

#include <chrono>
#include <cstdint>

namespace engine::time
{

class Timeline
{
public:
    using clock = std::chrono::steady_clock;

    explicit Timeline(Timeline* parent = nullptr) noexcept;

    void start() noexcept;
    void reset() noexcept;

    void setParent(Timeline* parent) noexcept;
    Timeline* parent() const noexcept;

    void setPaused(bool paused) noexcept;
    void togglePause() noexcept;
    bool isPaused() const noexcept;

    void setTimeScale(float scale) noexcept;
    float timeScale() const noexcept;

    // Advances the timeline and returns the scaled delta time in seconds.
    double tick() noexcept;

    double deltaSeconds() const noexcept;
    double totalTimeSeconds() const noexcept;

private:
    Timeline* parent_;
    clock::time_point start_;
    clock::time_point lastTick_;

    double totalTimeSeconds_;
    double deltaSeconds_;

    float timeScale_;
    bool paused_;
    bool started_;
};

} // namespace engine::time
