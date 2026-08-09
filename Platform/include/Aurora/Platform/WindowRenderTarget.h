/** ****************************************************************************
  Adapts a PlatformWindow to Aurora::RenderTarget so the main window can own
  Viewports (and therefore auto-resize) the same way a RenderTexture does -
  no per-frame width/height plumbing needed in the app.

  Cheap by design: update() is a single bool check (consumeResized() - a flag
  set once per SDL resize event, not a syscall) and only touches
  mWidth/mHeight when the window actually changed size. Every Viewport reads
  those through RenderTarget::getWidth()/getHeight(), so a resize propagates
  to every viewport automatically, and GLStateCacheManager still filters out
  the actual glViewport/glScissor calls unless the pixels really changed.
**************************************************************************** */
#ifndef __Aurora_Platform_WindowRenderTarget_H__
#define __Aurora_Platform_WindowRenderTarget_H__

#include "Aurora/RenderTarget.h"

namespace Aurora
{
namespace Platform
{

class Device;

class WindowRenderTarget : public RenderTarget
{
public:
    explicit WindowRenderTarget(Device* devices);

    // Call once per frame, after update() - refreshes mWidth/mHeight only
    // if the window actually resized since the last call.
    void update();

    void bind() override;
    void unbind() override;

private:
    Device* mDevice;
};

} // namespace Platform
} // namespace Aurora

#endif
