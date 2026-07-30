/** ****************************************************************************
  A rectangular region of a RenderTarget, in relative [0,1] coordinates so it
  tracks the target's current size automatically (e.g. on window resize, no
  per-frame app-side width/height plumbing needed) - mirrors Ogre::Viewport.

  Needed whenever more than one Viewport shares a RenderTarget (split-screen,
  picture-in-picture, minimap render-to-texture, etc.); a single full-screen
  viewport (0,0,1,1) is the common case and costs nothing extra - the scissor
  test only gets enabled when a viewport doesn't cover the whole target.
**************************************************************************** */
#ifndef __Aurora_Viewport_H__
#define __Aurora_Viewport_H__

namespace Aurora
{

class RenderTarget;

class Viewport
{
public:
    Viewport(RenderTarget* target, float left, float top, float width, float height)
        : mTarget(target), mLeft(left), mTop(top), mWidth(width), mHeight(height) {}

    RenderTarget* getTarget() const { return mTarget; }

    float getLeft() const { return mLeft; }
    float getTop() const { return mTop; }
    float getWidth() const { return mWidth; }
    float getHeight() const { return mHeight; }
    void setDimensions(float left, float top, float width, float height);

    // Converts the relative rect to actual pixels against the target's
    // *current* getWidth()/getHeight() - always up to date after a resize.
    void getActualDimensions(int& x, int& y, int& width, int& height) const;

    // False only if this viewport doesn't cover the whole target - i.e. the
    // scissor test needs to be enabled to avoid clipping clear()/drawing
    // into a neighbouring viewport.
    bool coversWholeTarget() const;

private:
    RenderTarget* mTarget;
    float mLeft, mTop, mWidth, mHeight; // relative [0,1]
};

} // namespace Aurora

#endif
