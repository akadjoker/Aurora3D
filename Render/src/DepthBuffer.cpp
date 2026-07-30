/** ****************************************************************************
  DepthBuffer / FBO implementation.
**************************************************************************** */
#include "Aurora/DepthBuffer.h"
#include "Aurora/Texture.h"
#include "Aurora/Log.h"
#include "Aurora/GLStateCacheManager.h"
#include <string>

namespace Aurora
{

DepthBuffer::DepthBuffer(int width, int height, bool createTexture)
    : mWidth(width), mHeight(height), mCreateTexture(createTexture),
      mFBO(0), mDepthHandle(0), mColourHandle(0), mDepthTexture(nullptr)
{
}

DepthBuffer::~DepthBuffer()
{
    // GL handles are freed via release(); the destructor only frees memory.
    delete mDepthTexture;
}

void DepthBuffer::release()
{
    GLStateCacheManager& cache = GLStateCacheManager::getSingleton();
    if (mDepthTexture)
        mDepthTexture->release();
    if (mDepthHandle && !mCreateTexture)
    {
        cache.deleteGLRenderBuffer(mDepthHandle);
        mDepthHandle = 0;
    }
    if (mColourHandle)
    {
        cache.deleteGLRenderBuffer(mColourHandle);
        mColourHandle = 0;
    }
    if (mFBO)
    {
        cache.deleteGLFrameBuffer(GL_FRAMEBUFFER, mFBO);
        mFBO = 0;
    }
}

bool DepthBuffer::create()
{
    GLStateCacheManager& cache = GLStateCacheManager::getSingleton();

    glGenFramebuffers(1, &mFBO);
    cache.bindGLFrameBuffer(GL_FRAMEBUFFER, mFBO);

    // Colour renderbuffer (needed for a complete framebuffer when rendering)
    glGenRenderbuffers(1, &mColourHandle);
    cache.bindGLRenderBuffer(mColourHandle);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, mWidth, mHeight);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, mColourHandle);

    if (mCreateTexture)
    {
        mDepthTexture = new Texture("DepthBuffer_" + std::to_string(mWidth) + "x" + std::to_string(mHeight));
        mDepthTexture->setFilter(TFO_POINT);
        mDepthTexture->setAddressMode(TAM_CLAMP);
        mDepthTexture->createDepthBuffer(mWidth, mHeight, PF_DEPTH24);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, mDepthTexture->getHandle(), 0);
    }
    else
    {
        glGenRenderbuffers(1, &mDepthHandle);
        cache.bindGLRenderBuffer(mDepthHandle);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, mWidth, mHeight);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, mDepthHandle);
    }

    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        Log::error("DepthBuffer FBO incomplete: %d", status);
        return false;
    }

    cache.bindGLFrameBuffer(GL_FRAMEBUFFER, 0);
    return true;
}

void DepthBuffer::bind()
{
    GLStateCacheManager::getSingleton().bindGLFrameBuffer(GL_FRAMEBUFFER, mFBO);
}

void DepthBuffer::unbind()
{
    GLStateCacheManager::getSingleton().bindGLFrameBuffer(GL_FRAMEBUFFER, 0);
}

} // namespace Aurora
