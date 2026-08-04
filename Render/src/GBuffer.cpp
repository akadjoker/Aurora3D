/** ****************************************************************************
  GBuffer implementation.
**************************************************************************** */
#include "Aurora/GBuffer.h"
#include "Aurora/Texture.h"
#include "Aurora/TextureBuffer.h"
#include "Aurora/GLStateCacheManager.h"
#include "Aurora/Log.h"

namespace Aurora
{

GBuffer::GBuffer(const std::string& name, int width, int height)
    : RenderTarget(name, width, height), mAlbedo(nullptr), mNormal(nullptr), mDepth(nullptr)
{
}

GBuffer::~GBuffer()
{
    delete mAlbedo;
    delete mNormal;
    delete mDepth;
}

void GBuffer::release()
{
    if (mAlbedo) mAlbedo->release();
    if (mNormal) mNormal->release();
    if (mDepth) mDepth->release();
    mFBO.release();
}

bool GBuffer::create()
{
    if (mWidth <= 0 || mHeight <= 0)
    {
        Log::error("GBuffer '%s': invalid size %dx%d", mName.c_str(), mWidth, mHeight);
        return false;
    }

    mFBO.create();

    mAlbedo = new Texture(mName + "_albedo", TEX_TYPE_2D);
    mAlbedo->setFilter(TFO_POINT);
    mAlbedo->setAddressMode(TAM_CLAMP);
    mAlbedo->loadFromMemory(mWidth, mHeight, PF_R8G8B8A8, nullptr);
    mFBO.attachColour(TextureBuffer(mAlbedo->getHandle(), GL_TEXTURE_2D, 0, mWidth, mHeight), 0);

    // Normal needs signed, higher-precision storage - a plain 8-bit unorm
    // target would band visibly.
    mNormal = new Texture(mName + "_normal", TEX_TYPE_2D);
    mNormal->setFilter(TFO_POINT);
    mNormal->setAddressMode(TAM_CLAMP);
    mNormal->loadFromMemory(mWidth, mHeight, PF_RGBA16F, nullptr);
    mFBO.attachColour(TextureBuffer(mNormal->getHandle(), GL_TEXTURE_2D, 0, mWidth, mHeight), 1);

    mFBO.setDrawBuffers(2);

    mDepth = new Texture(mName + "_depth", TEX_TYPE_2D);
    mDepth->setFilter(TFO_POINT);
    mDepth->setAddressMode(TAM_CLAMP);
    mDepth->createDepthBuffer(mWidth, mHeight, PF_DEPTH24);
    mFBO.attachDepth(TextureBuffer(mDepth->getHandle(), GL_TEXTURE_2D, 0, mWidth, mHeight));

    if (!mFBO.checkComplete())
    {
        Log::error("GBuffer '%s': creation failed at %dx%d", mName.c_str(), mWidth, mHeight);
        FrameBufferObject::unbind();
        return false;
    }

    FrameBufferObject::unbind();
    return true;
}

void GBuffer::bind()
{
    mFBO.bind();
    GLStateCacheManager::getSingleton().setGLViewport(0, 0, mWidth, mHeight);
}

void GBuffer::unbind()
{
    FrameBufferObject::unbind();
}

} // namespace Aurora
