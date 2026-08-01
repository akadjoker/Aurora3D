/** ****************************************************************************
  Aurora Platform - Timer implementation (SDL2 backend).
**************************************************************************** */
#include "Aurora/Platform/Timer.h"
#include <SDL2/SDL.h>

namespace Aurora
{

Timer::Timer()
{
    reset();
}

void Timer::reset()
{
    mStartCounter = SDL_GetPerformanceCounter();
    mLastCounter = mStartCounter;
    mElapsedTime = 0.0;
    mDeltaTime = 0.0f;
    mPaused = false;
}

void Timer::tick()
{
    uint64_t now = SDL_GetPerformanceCounter();
    uint64_t freq = SDL_GetPerformanceFrequency();

    if (mPaused)
    {
        // Keep mLastCounter moving with real time so resume() doesn't see a
        // huge gap and report one giant dt for the whole paused interval.
        mLastCounter = now;
        mDeltaTime = 0.0f;
        return;
    }

    double dt = (double)(now - mLastCounter) / (double)freq;
    mLastCounter = now;
    mDeltaTime = (float)dt;
    mElapsedTime += dt;
}

uint64_t Timer::getTicks() const
{
    return SDL_GetPerformanceCounter() - mStartCounter;
}

void Timer::pause()
{
    mPaused = true;
    mDeltaTime = 0.0f;
}

void Timer::resume()
{
    mPaused = false;
    mLastCounter = SDL_GetPerformanceCounter();
}

} // namespace Aurora
