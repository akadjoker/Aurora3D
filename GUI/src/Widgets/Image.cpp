#include "Aurora/UI/Widgets/Image.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

Image::Image(Environment* env, Element* parent, int id, const IntRect& rect)
    : Element(env, parent, id, rect)
    , mTextureId(0)
    , mTexWidth(0)
    , mTexHeight(0)
    , mKeepAspect(true)
{
    setType(ElementType::Image);
}

void Image::setTexture(unsigned int textureId, int texWidth, int texHeight)
{
    mTextureId = textureId;
    mTexWidth = texWidth;
    mTexHeight = texHeight;
}

void Image::draw()
{
    if (!mVisible)
        return;

    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!batch)
        return;
    applyClip(batch);

    if (mTextureId != 0)
    {
        float dstX = static_cast<float>(rectLeft(mAbsoluteRect));
        float dstY = static_cast<float>(rectTop(mAbsoluteRect));
        float dstW = static_cast<float>(mAbsoluteRect.width);
        float dstH = static_cast<float>(mAbsoluteRect.height);

        if (mKeepAspect && mTexWidth > 0 && mTexHeight > 0 && dstW > 0.f && dstH > 0.f)
        {
            float boxAspect = dstW / dstH;
            float imgAspect = static_cast<float>(mTexWidth) / static_cast<float>(mTexHeight);
            if (imgAspect > boxAspect)
            {
                float h = dstW / imgAspect;
                dstY += (dstH - h) * 0.5f;
                dstH = h;
            }
            else
            {
                float w = dstH * imgAspect;
                dstX += (dstW - w) * 0.5f;
                dstW = w;
            }
        }

        batch->SetColor(static_cast<unsigned char>(255), static_cast<unsigned char>(255),
                        static_cast<unsigned char>(255), static_cast<unsigned char>(255));
        batch->DrawTexture(mTextureId, dstX, dstY, dstW, dstH);
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
