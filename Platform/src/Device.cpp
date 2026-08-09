/** ****************************************************************************
  Aurora Platform - Device implementation (SDL2 backend).
**************************************************************************** */
#include "Aurora/Platform/Device.h"
#include "Aurora/Log.h"
#include "Aurora/OpenGL.h"
#include "Aurora/FileSystem.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Material.h"
#include "Aurora/Texture.h"
#include "Aurora/RenderTexture.h"
#include "Aurora/Platform/Input.h"
#include "SDLFileSystem.h"
#include <SDL2/SDL.h>
#include <cmath>

extern "C" const char *__lsan_default_suppressions()
{
    return "leak:libSDL2\n"
           "leak:SDL_DBus\n";
}

namespace Aurora
{
namespace Platform
{

Device::Device()
    : mWindow(nullptr), mContext(nullptr), mWidth(0), mHeight(0), mRunning(false),
      mResized(false), mMinimized(false), mFullscreen(false), mRelativeMouseMode(false),
      m_current(0.0), m_previous(0.0), m_update(0.0), m_draw(0.0), m_frame(0.0),
      m_target(0.0), m_ready(false), m_closekey(SDLK_ESCAPE), mMonitor(0), mDebugContext(false),
      mFpsHistory(), mFpsHistoryIndex(0), mFpsAverage(0.0f), mFpsLastSampleTime(0.0)
{
}

Device::~Device()
{
    destroy();
}

bool Device::create(const std::string& title, int width, int height, int monitor,
                    bool resizable, bool fullscreen)
{
#if defined(SDL_HINT_DBUS)
    SDL_SetHint(SDL_HINT_DBUS, "0");
#endif

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) < 0)
    {
        Log::error("SDL_Init failed: %s", SDL_GetError());
        return false;
    }

    mMonitor = monitor;

    // Set up SDL FileSystem implementation now that SDL is initialized
    FileSystem::setImplementation(new SDLFileSystem());
 
#if defined(AURORA_GL_WEB) || defined(AURORA_GL_ANDROID)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#endif
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    // GL_CONTEXT_DEBUG_FLAG/KHR_debug isn't universally available on
    // GLES/WebGL, and enableGLDebug (RenderSystem::initialize) already
    // guards the callback registration on GLAD_GL_KHR_debug/ARB_debug_output.
#if !defined(AURORA_GL_WEB)
    if (mDebugContext)
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);
#endif

    // SDL_GetNumVideoDisplays() returns a negative SDL error code on
    // failure, not 0 - clamp against 1 in that case so the (0,0) index
    // below is still valid instead of silently producing a bogus display.
    int monitorCount = SDL_GetNumVideoDisplays();
    if (monitorCount < 1)
    {
        Log::error("SDL_GetNumVideoDisplays failed: %s", SDL_GetError());
        monitorCount = 1;
    }
    if (mMonitor < 0 || mMonitor >= monitorCount)
    {
        Log::warning("Device::create: monitor %d out of range (0..%d), using 0",
                     mMonitor, monitorCount - 1);
        mMonitor = 0;
    }

    Uint32 windowFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN;
    if (resizable)
        windowFlags |= SDL_WINDOW_RESIZABLE;
    if (fullscreen)
        windowFlags |= SDL_WINDOW_FULLSCREEN_DESKTOP;

    mWindow = SDL_CreateWindow(title.c_str(),
                                SDL_WINDOWPOS_CENTERED_DISPLAY(mMonitor), SDL_WINDOWPOS_CENTERED_DISPLAY(mMonitor),
                                width, height, windowFlags);
    if (!mWindow)
    {
        Log::error("SDL_CreateWindow failed: %s", SDL_GetError());
        return false;
    }
    mFullscreen = fullscreen;

    mContext = SDL_GL_CreateContext(static_cast<SDL_Window*>(mWindow));
    if (!mContext)
    {
        Log::error("SDL_GL_CreateContext failed: %s", SDL_GetError());
        return false;
    }

    // Load GL function pointers on desktop (glad); other platforms link statically
#if defined(AURORA_GL_DESKTOP)
    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(SDL_GL_GetProcAddress)))
    {
        Log::error("gladLoadGLLoader failed");
        return false;
    }
#endif

    mWidth = width;
    mHeight = height;
    mRunning = true;

    Input::Init();

    if (!mRenderSystem.initialize(width, height, mDebugContext))
        return false;

    m_current = getTime();
    m_previous = m_current;
    m_ready = true;

    return true;
}

void Device::destroy()
{
    if (!mWindow && !mContext && !mRunning)
        return;

    GpuProgramManager::getSingleton().removeAll();
    MaterialManager::getSingleton().removeAll();
    TextureManager::getSingleton().removeAll();
    RenderTextureManager::getSingleton().removeAll();
    mRenderSystem.shutdown();

    bool hadWindow = (mWindow != nullptr);

    if (mContext)
    {
        SDL_GL_DeleteContext(mContext);
        mContext = nullptr;
    }
    if (mWindow)
    {
        SDL_DestroyWindow(static_cast<SDL_Window*>(mWindow));
        mWindow = nullptr;
    }
    if (hadWindow)
        SDL_Quit();
    FileSystem::setImplementation(nullptr);
    mRunning = false;
    m_ready = false;
}

bool Device::isOpen() const
{
    return mRunning;
}

bool Device::isMinimized() const
{
    return mMinimized;
}

void Device::update()
{
    if (!m_ready) return;

    m_current = getTime();
    m_update = m_current - m_previous;
    m_previous = m_current;

    Input::Update();

    SDL_Event e;
    while (SDL_PollEvent(&e))
    {
        if (e.type == SDL_QUIT)
            mRunning = false;
        if (e.type == SDL_KEYDOWN && e.key.keysym.sym == m_closekey)
            mRunning = false;

        switch (e.type)
        {
            case SDL_KEYDOWN: Input::OnKeyDown(e.key); break;
            case SDL_KEYUP: Input::OnKeyUp(e.key); break;
            case SDL_MOUSEBUTTONDOWN: Input::OnMouseDown(e.button); break;
            case SDL_MOUSEBUTTONUP: Input::OnMouseUp(e.button); break;
            case SDL_MOUSEMOTION: Input::OnMouseMove(e.motion); break;
            case SDL_MOUSEWHEEL: Input::OnMouseWheel(e.wheel); break;
            case SDL_TEXTINPUT: Input::OnTextInput(e.text); break;
            case SDL_FINGERDOWN: Input::OnTouchDown(e.tfinger); break;
            case SDL_FINGERUP: Input::OnTouchUp(e.tfinger); break;
            case SDL_FINGERMOTION: Input::OnTouchMove(e.tfinger); break;
            default: break;
        }

        if (e.type == SDL_WINDOWEVENT)
        {
            switch (e.window.event)
            {
                case SDL_WINDOWEVENT_MINIMIZED:
                    mMinimized = true;
                    break;
                case SDL_WINDOWEVENT_RESTORED:
                case SDL_WINDOWEVENT_MAXIMIZED:
                    mMinimized = false;
                    break;
                case SDL_WINDOWEVENT_CLOSE:
                    mRunning = false;
                    break;
                case SDL_WINDOWEVENT_SIZE_CHANGED:
                    if (e.window.data1 != mWidth || e.window.data2 != mHeight)
                    {
                        mWidth = e.window.data1;
                        mHeight = e.window.data2;
                        mResized = true;
                    }
                    break;
                default:
                    break;
            }
        }
    }
}

void Device::flip()
{
    if (!m_ready) return;

    SDL_GL_SwapWindow(static_cast<SDL_Window*>(mWindow));

    m_current = getTime();
    m_draw = m_current - m_previous;
    m_previous = m_current;
    m_frame = m_update + m_draw;

    // Wait for the remainder of the target frame time, if any.
    if (m_target > 0.0 && m_frame < m_target)
    {
        wait(static_cast<float>((m_target - m_frame) * 1000.0));

        m_current = getTime();
        double waitTime = m_current - m_previous;
        m_previous = m_current;
        m_frame += waitTime; // Total frame time: update + draw + wait
    }

    // 30-sample / 0.5s rolling average, sampled once per finished frame.
    const int kCaptureFrames = 30;
    const float kAverageTime = 0.5f;
    const float kStep = kAverageTime / kCaptureFrames;
    if (m_frame > 0.0 && (m_current - mFpsLastSampleTime) > kStep)
    {
        mFpsLastSampleTime = m_current;
        mFpsHistoryIndex = (mFpsHistoryIndex + 1) % kCaptureFrames;
        mFpsAverage -= mFpsHistory[mFpsHistoryIndex];
        mFpsHistory[mFpsHistoryIndex] = static_cast<float>(m_frame) / kCaptureFrames;
        mFpsAverage += mFpsHistory[mFpsHistoryIndex];
    }
}

void Device::setTargetFPS(int fps)
{
    m_target = (fps < 1) ? 0.0 : 1.0 / fps;
}

int Device::getFPS()
{
    return mFpsAverage > 0.0f ? static_cast<int>(std::round(1.0f / mFpsAverage)) : 0;
}

double Device::getTime() const
{
    return static_cast<double>(SDL_GetTicks()) / 1000.0;
}

Uint32 Device::getTicks() const
{
    return SDL_GetTicks();
}

void Device::wait(float ms) const
{
    if (ms > 0.0f)
        SDL_Delay(static_cast<Uint32>(ms));
}

int Device::getWidth() const
{
    return mWidth;
}

int Device::getHeight() const
{
    return mHeight;
}

bool Device::consumeResized()
{
    bool resized = mResized;
    mResized = false;
    return resized;
}

void Device::setTitle(const std::string& title)
{
    if (mWindow)
        SDL_SetWindowTitle(static_cast<SDL_Window*>(mWindow), title.c_str());
}

void Device::setFullscreen(bool fullscreen)
{
    if (!mWindow) return;
    if (SDL_SetWindowFullscreen(static_cast<SDL_Window*>(mWindow),
                                 fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0) == 0)
    {
        mFullscreen = fullscreen;
    }
    else
    {
        Log::error("SDL_SetWindowFullscreen failed: %s", SDL_GetError());
    }
}

void Device::setVSync(bool enabled)
{
    if (SDL_GL_SetSwapInterval(enabled ? 1 : 0) != 0)
        Log::error("SDL_GL_SetSwapInterval failed: %s", SDL_GetError());
}

void Device::setRelativeMouseMode(bool enabled)
{
    if (SDL_SetRelativeMouseMode(enabled ? SDL_TRUE : SDL_FALSE) != 0)
        Log::error("SDL_SetRelativeMouseMode failed: %s", SDL_GetError());
    mRelativeMouseMode = enabled;
}

std::string Device::getClipboardText() const
{
    if (!SDL_HasClipboardText())
        return "";

    char* text = SDL_GetClipboardText();
    std::string result = text ? text : "";
    SDL_free(text);
    return result;
}

void Device::setClipboardText(const std::string& text)
{
    SDL_SetClipboardText(text.c_str());
}

void Device::setMonitor(int monitor)
{
    mMonitor = monitor;
    if (!mWindow) return;

    int monitorCount = SDL_GetNumVideoDisplays();
    if (monitor < 0 || monitor >= monitorCount) return;

    SDL_SetWindowPosition(static_cast<SDL_Window*>(mWindow),
                           SDL_WINDOWPOS_CENTERED_DISPLAY(monitor), SDL_WINDOWPOS_CENTERED_DISPLAY(monitor));
}

int Device::getMonitorCount() const
{
    // Needs SDL_INIT_VIDEO, which only create() performs - returns a
    // negative SDL error code if called before create().
    return SDL_GetNumVideoDisplays();
}

} // namespace Platform
} // namespace Aurora
