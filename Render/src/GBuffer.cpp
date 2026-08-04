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
    : RenderTarget(name, width, height), mAlbedo(nullptr), mNormal(nullptr),
      mMaterial(nullptr), mDepth(nullptr)
{
}

GBuffer::~GBuffer()
{
    delete mAlbedo;
    delete mNormal;
    delete mMaterial;
    delete mDepth;
}

void GBuffer::release()
{
    if (mAlbedo) mAlbedo->release();
    if (mNormal) mNormal->release();
    if (mMaterial) mMaterial->release();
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

    // emissive.rgb + ambient occlusion. 16F keeps emissive HDR so bloom can
    // react to values above 1.0 without clipping them in the G-buffer.
    mMaterial = new Texture(mName + "_material", TEX_TYPE_2D);
    mMaterial->setFilter(TFO_POINT);
    mMaterial->setAddressMode(TAM_CLAMP);
    mMaterial->loadFromMemory(mWidth, mHeight, PF_RGBA16F, nullptr);
    mFBO.attachColour(TextureBuffer(mMaterial->getHandle(), GL_TEXTURE_2D, 0, mWidth, mHeight), 2);

    mFBO.setDrawBuffers(3);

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
