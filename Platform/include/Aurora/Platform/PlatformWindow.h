/** ****************************************************************************
  Aurora Platform - abstract window/context interface.
  No backend (SDL2, GLFW, native) is referenced here; concrete
  implementations live under Platform/src/<Backend>/.
**************************************************************************** */
#ifndef __Aurora_Platform_PlatformWindow_H__
#define __Aurora_Platform_PlatformWindow_H__

#include <string>

namespace Aurora
{
namespace Platform
{

class PlatformWindow
{
public:
    virtual ~PlatformWindow() {}

    // debugContext requests a GL debug context (SDL_GL_CONTEXT_DEBUG_FLAG or
    // equivalent) so RenderSystem::initialize() can register a KHR_debug callback.
    virtual bool create(const std::string& title, int width, int height, bool debugContext = false) = 0;
    virtual void destroy() = 0;

    virtual bool isOpen() const = 0;
    virtual void pollEvents() = 0;
    virtual void swapBuffers() = 0;

    virtual int getWidth() const = 0;
    virtual int getHeight() const = 0;

    // True if the window size changed since the previous call to
    // consumeResized() (or since creation). Reading it clears the flag.
    virtual bool consumeResized() = 0;

    virtual bool isMinimized() const = 0;

    virtual void setTitle(const std::string& title) = 0;

    virtual void setFullscreen(bool fullscreen) = 0;
    virtual bool isFullscreen() const = 0;

    virtual void setVSync(bool enabled) = 0;

    // Hides the cursor and confines it to the window, delivering raw
    // relative motion (used for mouse-look while a look button is held).
    virtual void setRelativeMouseMode(bool enabled) = 0;
    virtual bool isRelativeMouseMode() const = 0;

    // Function pointer loader compatible with GLADloadproc, e.g. for
    // gladLoadGLLoader((GLADloadproc)window->getGLGetProcAddress()).
    typedef void* (*GLGetProcAddressFn)(const char* name);
    virtual GLGetProcAddressFn getGLGetProcAddress() const = 0;
};

} // namespace Platform
} // namespace Aurora

#endif
