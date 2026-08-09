/** ****************************************************************************
  Aurora Platform - Device: owns the whole SDL lifecycle so demos don't
  have to. create()/destroy() bring up (and tear down, in the right order)
  SDL itself, the window+GL context, Aurora::Platform::Input,
  Aurora::FileSystem's SDL implementation, and Aurora::RenderSystem.
  update()/flip() drive the per-frame event pump, Input::Update(), and
  buffer swap.
**************************************************************************** */
#ifndef __Aurora_Platform_Device_H__
#define __Aurora_Platform_Device_H__

#include "Aurora/RenderSystem.h"
#include <SDL2/SDL.h>
#include <string>

namespace Aurora
{
namespace Platform
{

class Device
{
public:
    Device();
    ~Device();

 
    bool create(const std::string& title, int width, int height, int monitor = 0,
                bool resizable = true, bool fullscreen = false);

    // Requests a GL debug context + registers a KHR_debug/ARB_debug_output
    // callback (routed through Aurora::Log) in RenderSystem::initialize().
    // Call before create() - if never called, create() opens a plain
    // (non-debug) context and no callback is installed.
    void setDebugContext(bool enable = true) { mDebugContext = enable; }
    bool isDebugContext() const { return mDebugContext; }

 
    void destroy();

    bool isOpen() const;
    bool isMinimized() const;

    // Input::Update() + SDL event pump. Call once per frame before touching
    // input or rendering.
    void update();
    // Swaps the window's GL buffers, then sleeps (if setTargetFPS() capped
    // the rate and the frame finished early) and updates getFPS(). Call
    // once per frame after rendering.
    void flip();

    // Total time (update + draw + any Wait()) for the frame most recently
    // finished by flip(). Same value getFrameTime() would return.
    float getDeltaTime() const { return (float)m_frame; }
    float getFrameTime() const { return (float)m_frame; }

    // Caps the frame rate: flip() sleeps (SDL_Delay, via Wait()) at the
    // end of the frame if it finished early. fps < 1 means uncapped.
    void setTargetFPS(int fps);

    // Smoothed FPS - 30-sample / 0.5s rolling average of getFrameTime().
    int getFPS();

    // Seconds / milliseconds since SDL_Init (SDL_GetTicks()-based).
    double getTime() const;
    Uint32 getTicks() const;
    void wait(float ms) const;

    // SDL_Keycode (e.g. SDLK_ESCAPE) that closes the window when pressed,
    // checked by update(). Defaults to SDLK_ESCAPE.
    void setExitKey(Sint32 key) { m_closekey = key; }
    Sint32 getExitKey() const { return m_closekey; }

    RenderSystem& getRenderSystem() { return mRenderSystem; }

    int getWidth() const;
    int getHeight() const;

    // True if the window size changed since the previous call to
    // consumeResized() (or since creation). Reading it clears the flag.
    bool consumeResized();

    void setTitle(const std::string& title);

    void setFullscreen(bool fullscreen);
    bool isFullscreen() const { return mFullscreen; }

    void setVSync(bool enabled);

    // Hides the cursor and confines it to the window, delivering raw
    // relative motion (used for mouse-look while a look button is held).
    void setRelativeMouseMode(bool enabled);
    bool isRelativeMouseMode() const { return mRelativeMouseMode; }

    // SDL_GetClipboardText/SDL_SetClipboardText.
    std::string getClipboardText() const;
    void setClipboardText(const std::string& text);

    // Multi-monitor: which display (0, 1, ...) the window opens/moves to.
    // setMonitor() is callable before create() (remembered, used when the
    // window is first positioned) or after (moves the already-open window
    // there now). getMonitorCount() needs SDL_INIT_VIDEO, so only call it
    // after create().
    void setMonitor(int monitor);
    int getMonitor() const { return mMonitor; }
    int getMonitorCount() const;

private:
    void* mWindow;   // SDL_Window*
    void* mContext;  // SDL_GLContext
    RenderSystem mRenderSystem;
    int mWidth, mHeight;
    bool mRunning;
    bool mResized;
    bool mMinimized;
    bool mFullscreen;
    bool mRelativeMouseMode;

    double m_current;   // GetTime() at the start of the frame most recently begun/finished
    double m_previous;  // GetTime() at the previous mark (rolls forward each Run()/Flip() step)
    double m_update;    // update()'s own cost: time spent polling/updating input
    double m_draw;       // time between update() returning and flip() being called
    double m_frame;      // total frame time: m_update + m_draw + any Wait()
    double m_target;    // seconds per frame requested via setTargetFPS(), 0 = uncapped
    bool m_ready;
    Sint32 m_closekey;
    int mMonitor;
    bool mDebugContext;

    float mFpsHistory[30];
    int mFpsHistoryIndex;
    float mFpsAverage;
    double mFpsLastSampleTime;
};

} // namespace Platform
} // namespace Aurora

#endif
