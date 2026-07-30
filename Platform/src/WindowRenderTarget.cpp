/** ****************************************************************************
  WindowRenderTarget implementation.
**************************************************************************** */
#include "Aurora/Platform/WindowRenderTarget.h"
#include "Aurora/OpenGL.h"

namespace Aurora
{
namespace Platform
{

WindowRenderTarget::WindowRenderTarget(PlatformWindow* window)
    : RenderTarget("Window", window ? window->getWidth() : 0, window ? window->getHeight() : 0),
      mWindow(window)
{
    setActive(true);
}

void WindowRenderTarget::update()
{
    if (mWindow && mWindow->consumeResized())
    {
        mWidth = mWindow->getWidth();
        mHeight = mWindow->getHeight();
    }
}

void WindowRenderTarget::bind()
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void WindowRenderTarget::unbind()
{
}

} // namespace Platform
} // namespace Aurora
