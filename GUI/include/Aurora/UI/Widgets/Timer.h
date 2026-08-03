#pragma once

#include "Aurora/UI/Element.h"
#include <string>

namespace Aurora
{
namespace UI
{

enum class TimerMode
{
    Stopwatch, // counts up from 0
    Countdown, // counts down from duration toward 0
    Clock,     // shows the current system time (HH:MM:SS)
};

// A self-updating digital timer widget. Supports both stopwatch (counts up)
// and countdown (counts down from a set duration) modes. In countdown mode it
// automatically stops when reaching zero and fires a TimerFinished event.
class Timer : public Element
{
public:
    Timer(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void draw() override;
    virtual void update(float dt) override;

    void setMode(TimerMode mode) { mMode = mode; }
    TimerMode getMode() const { return mMode; }

    // Total duration used by countdown mode and as the upper clamp in stopwatch mode.
    void setDuration(float seconds);
    float getDuration() const { return mDuration; }

    // Current displayed time. In stopwatch mode it advances from 0; in countdown
    // mode it advances toward 0.
    float getTime() const { return mTime; }
    void setTime(float seconds);

    void start();
    void stop();
    void reset();
    bool isRunning() const { return mRunning; }

    // Formatting control.
    void showMilliseconds(bool show) { mShowMilliseconds = show; }
    bool isShowingMilliseconds() const { return mShowMilliseconds; }

    std::string getFormattedText() const
    {
        if (mMode == TimerMode::Clock)
            return formatClockTime();
        return formatTime(mTime);
    }

private:
    std::string formatTime(float seconds) const;
    std::string formatClockTime() const;

    TimerMode mMode;
    float mDuration;
    float mTime;
    bool mRunning;
    bool mShowMilliseconds;
    bool mFinishedFired;
};

} // namespace UI
} // namespace Aurora
