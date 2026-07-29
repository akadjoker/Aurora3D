/** ****************************************************************************
  Aurora Engine - base render target (window, texture, etc.).
**************************************************************************** */
#ifndef __Aurora_RenderTarget_H__
#define __Aurora_RenderTarget_H__

#include <string>

namespace Aurora
{

class RenderTarget
{
public:
    RenderTarget(const std::string& name, int width, int height)
        : mName(name), mWidth(width), mHeight(height), mActive(false) {}
    virtual ~RenderTarget() {}

    virtual void bind() = 0;
    virtual void unbind() = 0;

    const std::string& getName() const { return mName; }
    int getWidth() const { return mWidth; }
    int getHeight() const { return mHeight; }

    bool isActive() const { return mActive; }
    void setActive(bool active) { mActive = active; }

protected:
    std::string mName;
    int mWidth;
    int mHeight;
    bool mActive;
};

} // namespace Aurora

#endif
