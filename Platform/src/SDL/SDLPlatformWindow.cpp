/** ****************************************************************************
  Aurora Platform - SDL2 backend implementation.
**************************************************************************** */
#include "SDLPlatformWindow.h"
#include "Aurora/Log.h"
#include "Aurora/OpenGL.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Platform/Input.h"
#include "SDLFileSystem.h"
#include <SDL.h>

extern "C" const char *__lsan_default_suppressions()
{
    return "leak:libSDL2\n"
           "leak:SDL_DBus\n";
}

namespace Aurora
{
namespace Platform
{

SDLPlatformWindow::SDLPlatformWindow()
    : mWindow(nullptr), mContext(nullptr), mWidth(0), mHeight(0), mRunning(false),
      mResized(false), mMinimized(false), mFullscreen(false), mRelativeMouseMode(false)
{
}

SDLPlatformWindow::~SDLPlatformWindow()
{
    destroy();
}

bool SDLPlatformWindow::create(const std::string& title, int width, int height, bool debugContext)
{
#if defined(SDL_HINT_DBUS)
    SDL_SetHint(SDL_HINT_DBUS, "0");
#endif

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) < 0)
    {
        Log::error("SDL_Init failed: %s", SDL_GetError());
        return false;
    }

    // Set up SDL FileSystem implementation now that SDL is initialized
    FileSystem::setImplementation(new SDLFileSystem());

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    if (debugContext)
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);

    mWindow = SDL_CreateWindow(title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                width, height, SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (!mWindow)
    {
        Log::error("SDL_CreateWindow failed: %s", SDL_GetError());
        return false;
    }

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
    return true;
}

void SDLPlatformWindow::destroy()
{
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
}

void SDLPlatformWindow::pollEvents()
{
    Input::Update();

    SDL_Event e;
    while (SDL_PollEvent(&e))
    {
        if (e.type == SDL_QUIT)
            mRunning = false;
        if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)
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
                default:
                    break;
            }
        }
    }

    // Deliberately not driven by SIZE_CHANGED/RESIZED/MAXIMIZED events at
    // all: which of those actually fire (and whether a maximize/fullscreen
    // toggle sends its own size event or not) varies by window manager -
    // on Linux especially, some never send one. Asking SDL for the real
    // current size directly, unconditionally, every call, sidesteps all
    // of that - mWidth/mHeight can never go stale regardless of which
    // events this WM does or doesn't bother sending.
    int w = 0, h = 0;
    SDL_GetWindowSize(static_cast<SDL_Window*>(mWindow), &w, &h);
    if (w != mWidth || h != mHeight)
    {
        mWidth = w;
        mHeight = h;
        mResized = true;
    }
}

void SDLPlatformWindow::swapBuffers()
{
    SDL_GL_SwapWindow(static_cast<SDL_Window*>(mWindow));
}

bool SDLPlatformWindow::consumeResized()
{
    bool resized = mResized;
    mResized = false;
    return resized;
}

void SDLPlatformWindow::setTitle(const std::string& title)
{
    if (mWindow)
        SDL_SetWindowTitle(static_cast<SDL_Window*>(mWindow), title.c_str());
}

void SDLPlatformWindow::setFullscreen(bool fullscreen)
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

void SDLPlatformWindow::setVSync(bool enabled)
{
    if (SDL_GL_SetSwapInterval(enabled ? 1 : 0) != 0)
        Log::error("SDL_GL_SetSwapInterval failed: %s", SDL_GetError());
}

void SDLPlatformWindow::setRelativeMouseMode(bool enabled)
{
    if (SDL_SetRelativeMouseMode(enabled ? SDL_TRUE : SDL_FALSE) != 0)
        Log::error("SDL_SetRelativeMouseMode failed: %s", SDL_GetError());
    mRelativeMouseMode = enabled;
}

PlatformWindow::GLGetProcAddressFn SDLPlatformWindow::getGLGetProcAddress() const
{
    return reinterpret_cast<GLGetProcAddressFn>(SDL_GL_GetProcAddress);
}

} // namespace Platform
} // namespace Aurora
