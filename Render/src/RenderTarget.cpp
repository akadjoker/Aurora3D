/** ****************************************************************************
  RenderTarget implementation (out-of-line so ~RenderTarget() can see the
  complete Viewport type to delete owned viewports).
**************************************************************************** */
#include "Aurora/RenderTarget.h"
#include "Aurora/Viewport.h"

namespace Aurora
{

RenderTarget::~RenderTarget()
{
    removeAllViewports();
}

Viewport* RenderTarget::addViewport(float left, float top, float width, float height)
{
    Viewport* vp = new Viewport(this, left, top, width, height);
    mViewports.push_back(vp);
    return vp;
}

void RenderTarget::removeAllViewports()
{
    for (Viewport* vp : mViewports) delete vp;
    mViewports.clear();
}

} // namespace Aurora
