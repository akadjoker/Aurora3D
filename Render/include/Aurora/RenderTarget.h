#ifndef __Aurora_RenderTarget_H__
#define __Aurora_RenderTarget_H__

#include <string>
#include <vector>

namespace Aurora
{

class Viewport;

class RenderTarget
{
public:
    RenderTarget(const std::string& name, int width, int height)
        : mName(name), mWidth(width), mHeight(height), mActive(false) {}
    virtual ~RenderTarget();

    virtual void bind() = 0;
    virtual void unbind() = 0;

    const std::string& getName() const { return mName; }
    int getWidth() const { return mWidth; }
    int getHeight() const { return mHeight; }

    bool isActive() const { return mActive; }
    void setActive(bool active) { mActive = active; }

    // Adds a viewport covering [left,top]..[left+width,top+height] of this
    // target, in relative [0,1] coordinates. Defaults to full-target. Owned
    // by this RenderTarget - do not delete it yourself.
    Viewport* addViewport(float left = 0.0f, float top = 0.0f, float width = 1.0f, float height = 1.0f);
    const std::vector<Viewport*>& getViewports() const { return mViewports; }
    void removeAllViewports();

protected:
    std::string mName;
    int mWidth;
    int mHeight;
    bool mActive;
    std::vector<Viewport*> mViewports;
};

} // namespace Aurora

#endif
