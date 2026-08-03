#include "Aurora/UI/Widgets/Timer.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"
#include <cstdio>
#include <ctime>

namespace Aurora
{
namespace UI
{

namespace
{
const int kTimerFontSize = 20;
}

Timer::Timer(Environment* env, Element* parent, int id, const IntRect& rect)
    : Element(env, parent, id, rect)
    , mMode(TimerMode::Stopwatch)
    , mDuration(0.0f)
    , mTime(0.0f)
    , mRunning(false)
    , mShowMilliseconds(true)
    , mFinishedFired(false)
{
    setType(ElementType::Timer);
}

void Timer::setDuration(float seconds)
{
    mDuration = Max(seconds, 0.0f);
    if (mMode == TimerMode::Countdown)
        mTime = Clamp(mTime, 0.0f, mDuration);
}

void Timer::setTime(float seconds)
{
    if (mMode == TimerMode::Countdown)
        mTime = Clamp(seconds, 0.0f, mDuration);
    else
        mTime = Clamp(seconds, 0.0f, mDuration);
}

void Timer::start()
{
    // Clock mode ignores start/stop/reset - it always shows the current time.
    if (mMode == TimerMode::Clock)
        return;

    // Once a stopwatch/countdown has reached its limit and fired TimerFinished,
    // a plain start() is ignored until reset() is called.
    if (mFinishedFired)
        return;
    mRunning = true;
}

void Timer::stop()
{
    if (mMode == TimerMode::Clock)
        return;
    mRunning = false;
}

void Timer::reset()
{
    if (mMode == TimerMode::Clock)
        return;

    mRunning = false;
    mFinishedFired = false;
    if (mMode == TimerMode::Countdown)
        mTime = mDuration;
    else
        mTime = 0.0f;
}

void Timer::update(float dt)
{
    if (mMode == TimerMode::Clock)
    {
        std::time_t now = std::time(nullptr);
        std::tm* local = std::localtime(&now);
        if (local)
            mTime = static_cast<float>(local->tm_hour * 3600 + local->tm_min * 60 + local->tm_sec);
        return;
    }

    if (!mRunning)
        return;

    if (mMode == TimerMode::Countdown)
    {
        mTime -= dt;
        if (mTime <= 0.0f)
        {
            mTime = 0.0f;
            mRunning = false;
            if (!mFinishedFired)
            {
                mFinishedFired = true;
                Event evt;
                evt.type = EventType::TimerFinished;
                evt.caller = this;
                if (mParent)
                    mParent->onEvent(evt);
            }
        }
    }
    else
    {
        mTime += dt;
        if (mDuration > 0.0f && mTime >= mDuration)
        {
            mTime = mDuration;
            mRunning = false;
            if (!mFinishedFired)
            {
                mFinishedFired = true;
                Event evt;
                evt.type = EventType::TimerFinished;
                evt.caller = this;
                if (mParent)
                    mParent->onEvent(evt);
            }
        }
    }
}

std::string Timer::formatTime(float seconds) const
{
    int totalSeconds = static_cast<int>(seconds);
    int minutes = totalSeconds / 60;
    int secs = totalSeconds % 60;

    char buf[32];
    if (mShowMilliseconds)
    {
        int millis = static_cast<int>((seconds - static_cast<float>(totalSeconds)) * 100.0f);
        std::snprintf(buf, sizeof(buf), "%02d:%02d.%02d", minutes, secs, millis);
    }
    else
    {
        std::snprintf(buf, sizeof(buf), "%02d:%02d", minutes, secs);
    }
    return std::string(buf);
}

std::string Timer::formatClockTime() const
{
    int totalSeconds = static_cast<int>(mTime);
    int hours = totalSeconds / 3600;
    int minutes = (totalSeconds / 60) % 60;
    int secs = totalSeconds % 60;

    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", hours, minutes, secs);
    return std::string(buf);
}

void Timer::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    // Neutral panel background so the timer reads as a distinct display unit.
    skin->draw2DRectangle(skin->getColor(DefaultColor::Window), mAbsoluteRect, &mAbsoluteClippingRect);

    Font* font = skin->getFont();
    if (font)
    {
        std::string text = getFormattedText();
        setText(text);

        Color textColor = mEnabled ? skin->getColor(DefaultColor::ButtonText)
                                   : skin->getColor(DefaultColor::GrayText);

        int textWidth = font->getTextWidth(batch, text, kTimerFontSize);
        int textX = rectLeft(mAbsoluteRect) + (mAbsoluteRect.width - textWidth) / 2;
        int textY = rectTop(mAbsoluteRect) + (mAbsoluteRect.height - font->getLineHeight(kTimerFontSize)) / 2;
        font->drawText(batch, text, textX, textY, kTimerFontSize, textColor);
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
