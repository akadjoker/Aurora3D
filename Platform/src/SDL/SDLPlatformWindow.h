/** ****************************************************************************
  Aurora Platform - SDL2 backend.
**************************************************************************** */
#ifndef __Aurora_Platform_SDLPlatformWindow_H__
#define __Aurora_Platform_SDLPlatformWindow_H__

#include "Aurora/Platform/PlatformWindow.h"

 

namespace Aurora
{
namespace Platform
{

class SDLPlatformWindow : public PlatformWindow
{
public:
    SDLPlatformWindow();
    ~SDLPlatformWindow() override;

    bool create(const std::string& title, int width, int height, bool debugContext = false) override;
    void destroy() override;

    bool isOpen() const override { return mRunning; }
    void pollEvents() override;
    void swapBuffers() override;

    int getWidth() const override { return mWidth; }
    int getHeight() const override { return mHeight; }

    bool consumeResized() override;
    bool isMinimized() const override { return mMinimized; }

    void setTitle(const std::string& title) override;

    void setFullscreen(bool fullscreen) override;
    bool isFullscreen() const override { return mFullscreen; }

    void setVSync(bool enabled) override;

    void setRelativeMouseMode(bool enabled) override;
    bool isRelativeMouseMode() const override { return mRelativeMouseMode; }

    GLGetProcAddressFn getGLGetProcAddress() const override;

private:
    void* mWindow;   // SDL_Window*
    void* mContext;  // SDL_GLContext
    int mWidth, mHeight;
    bool mRunning;
    bool mResized;
    bool mMinimized;
    bool mFullscreen;
    bool mRelativeMouseMode;
};

} // namespace Platform
} // namespace Aurora

#endif
