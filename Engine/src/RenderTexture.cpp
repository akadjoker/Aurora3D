/** ****************************************************************************
  Aurora Engine - RenderTexture implementation (FBO with colour + depth).
**************************************************************************** */
#include "Aurora/RenderTexture.h"
#include "Aurora/Log.h"
#include "Aurora/Texture.h"

namespace Aurora
{

RenderTexture::RenderTexture(const std::string& name, int width, int height, PixelFormat colourFormat, bool depthBuffer)
    : RenderTarget(name, width, height),
      mColourFormat(colourFormat), mDepthBuffer(depthBuffer),
      mFBO(0), mDepthRenderbuffer(0), mColourTexture(nullptr), mDepthTexture(nullptr)
{
}

RenderTexture::~RenderTexture()
{
    if (mFBO)
        glDeleteFramebuffers(1, &mFBO);
    if (mDepthRenderbuffer)
        glDeleteRenderbuffers(1, &mDepthRenderbuffer);
    delete mColourTexture;
    delete mDepthTexture;
}

bool RenderTexture::create()
{
    glGenFramebuffers(1, &mFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, mFBO);

    // Colour texture - render targets are re-rendered every frame, so no
    // mipmap chain is generated for them (bilinear, no TFO_TRILINEAR).
    mColourTexture = new Texture(mName + "_colour", TEX_TYPE_2D);
    mColourTexture->setFilter(TFO_BILINEAR);
    mColourTexture->setAddressMode(TAM_CLAMP);
    mColourTexture->loadFromMemory(mWidth, mHeight, mColourFormat, nullptr);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mColourTexture->getHandle(), 0);

    // Depth
    if (mDepthBuffer)
    {
        mDepthTexture = new Texture(mName + "_depth", TEX_TYPE_2D);
        mDepthTexture->setFilter(TFO_POINT);
        mDepthTexture->setAddressMode(TAM_CLAMP);
        mDepthTexture->createDepthBuffer(mWidth, mHeight, PF_DEPTH24);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, mDepthTexture->getHandle(), 0);
    }

    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        Log::error("RenderTexture FBO incomplete: %d", status);
        return false;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return true;
}

void RenderTexture::bind()
{
    glBindFramebuffer(GL_FRAMEBUFFER, mFBO);
    glViewport(0, 0, mWidth, mHeight);
}

void RenderTexture::unbind()
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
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
        delete it->second;
        mRenderTextures.erase(it);
    }
}

void RenderTextureManager::removeAll()
{
    for (auto& kv : mRenderTextures)
        delete kv.second;
    mRenderTextures.clear();
}

RenderTextureManager::~RenderTextureManager()
{
    removeAll();
}

} // namespace Aurora
