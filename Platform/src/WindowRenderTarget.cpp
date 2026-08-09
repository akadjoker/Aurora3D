/** ****************************************************************************
  WindowRenderTarget implementation.
**************************************************************************** */
#include "Aurora/Platform/WindowRenderTarget.h"
#include "Aurora/Platform/Device.h"
#include "Aurora/OpenGL.h"
#include "Aurora/GLStateCacheManager.h"

namespace Aurora
{
namespace Platform
{

WindowRenderTarget::WindowRenderTarget(Device* devices)
    : RenderTarget("Window", devices ? devices->getWidth() : 0, devices ? devices->getHeight() : 0),
      mDevice(devices)
{
    setActive(true);
}

void WindowRenderTarget::update()
{
    if (mDevice && mDevice->consumeResized())
    {
        mWidth = mDevice->getWidth();
        mHeight = mDevice->getHeight();
    }
}

void WindowRenderTarget::bind()
{
    // Keep the real GL binding and the engine cache synchronized. A raw
    // glBindFramebuffer(0) here made a later bind of the previously active
    // offscreen target look redundant to the cache, so it skipped the real
    // GL call and rendered into the wrong framebuffer.
    GLStateCacheManager& cache = GLStateCacheManager::getSingleton();
    cache.bindGLFrameBuffer(GL_FRAMEBUFFER, 0);
    cache.setGLViewport(0, 0, mWidth, mHeight);
}

void WindowRenderTarget::unbind()
{
}

} // namespace Platform
} // namespace Aurora
