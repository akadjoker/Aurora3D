/** ****************************************************************************
  Viewport implementation.
**************************************************************************** */
#include "Aurora/Viewport.h"
#include "Aurora/RenderTarget.h"

namespace Aurora
{

void Viewport::setDimensions(float left, float top, float width, float height)
{
    mLeft = left;
    mTop = top;
    mWidth = width;
    mHeight = height;
}

void Viewport::getActualDimensions(int& x, int& y, int& width, int& height) const
{
    int tw = mTarget ? mTarget->getWidth() : 0;
    int th = mTarget ? mTarget->getHeight() : 0;
    x = static_cast<int>(mLeft * tw);
    y = static_cast<int>(mTop * th);
    width = static_cast<int>(mWidth * tw);
    height = static_cast<int>(mHeight * th);
}

bool Viewport::coversWholeTarget() const
{
    return mLeft <= 0.0f && mTop <= 0.0f && mWidth >= 1.0f && mHeight >= 1.0f;
}

} // namespace Aurora
