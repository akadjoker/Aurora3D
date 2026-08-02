#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

 
class Image : public Element
{
public:
    Image(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void draw() override;

 
    void setTexture(unsigned int textureId, int texWidth = 0, int texHeight = 0);
    unsigned int getTexture() const { return mTextureId; }

    void setKeepAspect(bool keep) { mKeepAspect = keep; }
    bool isKeepingAspect() const { return mKeepAspect; }

private:
    unsigned int mTextureId;
    int mTexWidth;
    int mTexHeight;
    bool mKeepAspect;
};

} // namespace UI
} // namespace Aurora
