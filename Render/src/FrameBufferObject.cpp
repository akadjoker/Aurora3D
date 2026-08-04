/** ****************************************************************************
  FrameBufferObject implementation.
**************************************************************************** */
#include "Aurora/FrameBufferObject.h"
#include "Aurora/GLStateCacheManager.h"
#include "Aurora/Log.h"
#include <vector>

namespace Aurora
{

namespace
{
const char* framebufferStatusName(GLenum status)
{
    switch (status)
    {
        case GL_FRAMEBUFFER_COMPLETE: return "GL_FRAMEBUFFER_COMPLETE";
#ifdef GL_FRAMEBUFFER_UNDEFINED
        case GL_FRAMEBUFFER_UNDEFINED: return "GL_FRAMEBUFFER_UNDEFINED";
#endif
        case GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT: return "GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT";
        case GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT: return "GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT";
#ifdef GL_FRAMEBUFFER_INCOMPLETE_DRAW_BUFFER
        case GL_FRAMEBUFFER_INCOMPLETE_DRAW_BUFFER: return "GL_FRAMEBUFFER_INCOMPLETE_DRAW_BUFFER";
#endif
#ifdef GL_FRAMEBUFFER_INCOMPLETE_READ_BUFFER
        case GL_FRAMEBUFFER_INCOMPLETE_READ_BUFFER: return "GL_FRAMEBUFFER_INCOMPLETE_READ_BUFFER";
#endif
        case GL_FRAMEBUFFER_UNSUPPORTED: return "GL_FRAMEBUFFER_UNSUPPORTED";
#ifdef GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE
        case GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE: return "GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE";
#endif
#ifdef GL_FRAMEBUFFER_INCOMPLETE_LAYER_TARGETS
        case GL_FRAMEBUFFER_INCOMPLETE_LAYER_TARGETS: return "GL_FRAMEBUFFER_INCOMPLETE_LAYER_TARGETS";
#endif
        default: return "unknown framebuffer status";
    }
}
}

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
        Log::error("FrameBufferObject %u incomplete at %dx%d: %s (0x%04X)",
            mFBO, mWidth, mHeight, framebufferStatusName(status),
            static_cast<unsigned int>(status));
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
