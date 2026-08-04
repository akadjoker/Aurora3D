/** ****************************************************************************
  Aurora Engine - RenderTexture implementation (FBO with colour + depth).
**************************************************************************** */
#include "Aurora/RenderTexture.h"
#include "Aurora/Log.h"
#include "Aurora/Texture.h"
#include "Aurora/TextureBuffer.h"
#include "Aurora/GLStateCacheManager.h"

namespace Aurora
{

RenderTexture::RenderTexture(const std::string& name, int width, int height, PixelFormat colourFormat, bool depthBuffer)
    : RenderTarget(name, width, height),
      mColourFormat(colourFormat), mDepthBuffer(depthBuffer),
      mColourTexture(nullptr), mDepthTexture(nullptr)
{
}

RenderTexture::~RenderTexture()
{
    // GL handles are freed via release(); the destructor only frees memory.
    delete mColourTexture;
    delete mDepthTexture;
}

void RenderTexture::release()
{
    if (mColourTexture) mColourTexture->release();
    if (mDepthTexture) mDepthTexture->release();
    mFBO.release();
}

bool RenderTexture::create()
{
    if (mWidth <= 0 || mHeight <= 0)
    {
        Log::error("RenderTexture '%s': invalid size %dx%d", mName.c_str(), mWidth, mHeight);
        return false;
    }

    mFBO.create();

    // Colour texture - render targets are re-rendered every frame, so no
    // mipmap chain is generated for them (bilinear, no TFO_TRILINEAR).
    mColourTexture = new Texture(mName + "_colour", TEX_TYPE_2D);
    mColourTexture->setFilter(TFO_BILINEAR);
    mColourTexture->setAddressMode(TAM_CLAMP);
    mColourTexture->loadFromMemory(mWidth, mHeight, mColourFormat, nullptr);
    mFBO.attachColour(TextureBuffer(mColourTexture->getHandle(), GL_TEXTURE_2D, 0, mWidth, mHeight));

    // Depth
    if (mDepthBuffer)
    {
        mDepthTexture = new Texture(mName + "_depth", TEX_TYPE_2D);
        mDepthTexture->setFilter(TFO_POINT);
        mDepthTexture->setAddressMode(TAM_CLAMP);
        mDepthTexture->createDepthBuffer(mWidth, mHeight, PF_DEPTH24);
        mFBO.attachDepth(TextureBuffer(mDepthTexture->getHandle(), GL_TEXTURE_2D, 0, mWidth, mHeight));
    }

    if (!mFBO.checkComplete())
    {
        Log::error("RenderTexture '%s': creation failed at %dx%d (format=%d, depth=%s)",
            mName.c_str(), mWidth, mHeight, static_cast<int>(mColourFormat),
            mDepthBuffer ? "yes" : "no");
        FrameBufferObject::unbind();
        return false;
    }

    FrameBufferObject::unbind();
    return true;
}

void RenderTexture::bind()
{
    mFBO.bind();
    GLStateCacheManager::getSingleton().setGLViewport(0, 0, mWidth, mHeight);
}

void RenderTexture::unbind()
{
    FrameBufferObject::unbind();
}

RenderTexture* RenderTextureManager::createManual(const std::string& name, int width, int height,
                                                   PixelFormat colourFormat, bool depthBuffer)
{
    RenderTexture* rt = new RenderTexture(name, width, height, colourFormat, depthBuffer);
    if (rt->create())
    {
        mRenderTextures[name] = rt;
        return rt;
    }
    delete rt;
    return nullptr;
}

RenderTexture* RenderTextureManager::getByName(const std::string& name) const
{
    auto it = mRenderTextures.find(name);
    return (it != mRenderTextures.end()) ? it->second : nullptr;
}

void RenderTextureManager::remove(const std::string& name)
{
    auto it = mRenderTextures.find(name);
    if (it != mRenderTextures.end())
    {
        it->second->release();
        delete it->second;
        mRenderTextures.erase(it);
    }
}

void RenderTextureManager::removeAll()
{
    for (auto& kv : mRenderTextures)
    {
        kv.second->release();
        delete kv.second;
    }
    mRenderTextures.clear();
}

RenderTextureManager::~RenderTextureManager()
{
    removeAll();
}

} // namespace Aurora
