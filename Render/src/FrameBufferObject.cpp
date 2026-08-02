/** ****************************************************************************
  FrameBufferObject implementation.
**************************************************************************** */
#include "Aurora/FrameBufferObject.h"
#include "Aurora/GLStateCacheManager.h"
#include "Aurora/Log.h"
#include <vector>

namespace Aurora
{

void FrameBufferObject::create()
{
    if (!mFBO)
        glGenFramebuffers(1, &mFBO);
}

void FrameBufferObject::release()
{
    if (mFBO)
    {
        GLStateCacheManager::getSingleton().deleteGLFrameBuffer(GL_FRAMEBUFFER, mFBO);
        mFBO = 0;
    }
}

void FrameBufferObject::attachColour(const TextureBuffer& surface, unsigned int index)
{
    GLStateCacheManager::getSingleton().bindGLFrameBuffer(GL_FRAMEBUFFER, mFBO);
    surface.bindToFramebuffer(GL_COLOR_ATTACHMENT0 + index);
    mWidth = surface.getWidth();
    mHeight = surface.getHeight();
}

void FrameBufferObject::setDrawBuffers(unsigned int count)
{
    GLStateCacheManager::getSingleton().bindGLFrameBuffer(GL_FRAMEBUFFER, mFBO);
    std::vector<GLenum> bufs(count);
    for (unsigned int i = 0; i < count; ++i)
        bufs[i] = GL_COLOR_ATTACHMENT0 + i;
    glDrawBuffers(static_cast<GLsizei>(count), bufs.data());
}

void FrameBufferObject::attachDepth(const TextureBuffer& surface)
{
    GLStateCacheManager::getSingleton().bindGLFrameBuffer(GL_FRAMEBUFFER, mFBO);
    surface.bindToFramebuffer(GL_DEPTH_ATTACHMENT);
}

void FrameBufferObject::setNoColourBuffer()
{
    // glDrawBuffer(GL_NONE) (singular) doesn't exist on GLES3.0/WebGL2 - only
    // the plural glDrawBuffers array form does, so use that everywhere for a
    // single portable path.
    GLStateCacheManager::getSingleton().bindGLFrameBuffer(GL_FRAMEBUFFER, mFBO);
    GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
}

void FrameBufferObject::attachDepthRenderBuffer(GLuint rbo)
{
    GLStateCacheManager& cache = GLStateCacheManager::getSingleton();
    cache.bindGLFrameBuffer(GL_FRAMEBUFFER, mFBO);
    cache.bindGLRenderBuffer(rbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rbo);
}

bool FrameBufferObject::checkComplete() const
{
    GLStateCacheManager::getSingleton().bindGLFrameBuffer(GL_FRAMEBUFFER, mFBO);
    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        Log::error("FrameBufferObject incomplete: %d", status);
        return false;
    }
    return true;
}

void FrameBufferObject::bind() const
{
    GLStateCacheManager::getSingleton().bindGLFrameBuffer(GL_FRAMEBUFFER, mFBO);
}

void FrameBufferObject::unbind()
{
    GLStateCacheManager::getSingleton().bindGLFrameBuffer(GL_FRAMEBUFFER, 0);
}

} // namespace Aurora
