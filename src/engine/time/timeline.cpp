#include "timeline.h"

#include <algorithm>

namespace engine::time
{

namespace
{
constexpr float kMinimumScale = 0.0001f;
}

Timeline::Timeline(Timeline* parent) noexcept
    : parent_(parent),
      start_(clock::time_point{}),
      lastTick_(clock::time_point{}),
      totalTimeSeconds_(0.0),
      deltaSeconds_(0.0),
      timeScale_(1.0f),
      paused_(false),
      started_(false)
{
}

void Timeline::start() noexcept
{
    start_ = clock::now();
    lastTick_ = start_;
    totalTimeSeconds_ = 0.0;
    deltaSeconds_ = 0.0;
    started_ = true;
}

void Timeline::reset() noexcept
{
    started_ = false;
    totalTimeSeconds_ = 0.0;
    deltaSeconds_ = 0.0;
}

void Timeline::setParent(Timeline* parent) noexcept
{
    parent_ = parent;
}

Timeline* Timeline::parent() const noexcept
{
    return parent_;
}

void Timeline::setPaused(bool paused) noexcept
{
    paused_ = paused;
}

void Timeline::togglePause() noexcept
{
    setPaused(!paused_);
}

bool Timeline::isPaused() const noexcept
{
    if (parent_ && parent_->isPaused())
    {
        return true;
    }
    return paused_;
}

void Timeline::setTimeScale(float scale) noexcept
{
    timeScale_ = std::max(scale, kMinimumScale);
}

float Timeline::timeScale() const noexcept
{
    return timeScale_;
}

double Timeline::tick() noexcept
{
    if (!started_)
    {
        start();
    }

    double rawDelta = 0.0;

    if (parent_)
    {
        rawDelta = parent_->deltaSeconds();
    }
    else
    {
        const clock::time_point now = clock::now();
        rawDelta = std::chrono::duration<double>(now - lastTick_).count();
        lastTick_ = now;
    }

    if (isPaused())
    {
        deltaSeconds_ = 0.0;
        return deltaSeconds_;
    }

    deltaSeconds_ = rawDelta * static_cast<double>(timeScale_);
    totalTimeSeconds_ += deltaSeconds_;
    return deltaSeconds_;
}

double Timeline::deltaSeconds() const noexcept
{
    return deltaSeconds_;
}

double Timeline::totalTimeSeconds() const noexcept
{
    return totalTimeSeconds_;
}

} // namespace engine::time
