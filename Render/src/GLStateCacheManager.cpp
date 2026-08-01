 
#include "Aurora/GLStateCacheManager.h"

namespace Aurora
{

void GLStateCacheManager::initializeCache()
{
    // Idempotent: this is a process-wide singleton, and more than one
    // subsystem (RenderSystem, BatchRenderer, ...) may share the same GL
    // context and each try to initialize it. Only the first caller should
    // reset the bookkeeping - a second reset would forget every real state
    // change made since (e.g. RenderSystem::initialize()'s own
    // setDepthTest(true)/setCullFace(true)), silently desyncing the cache
    // from the real GL state: a later request for whatever value the cache
    // now (wrongly) believes is already current gets skipped instead of
    // issuing the real glEnable/glDisable/glBindTexture/... call.
    if (mInitialized) return;
    mInitialized = true;

    mProgramSwitches = 0;
    mTextureSwitches = 0;
    mBoundVertexArray = 0;
    mBoundProgram = 0;
    mBoundBuffers.clear();
    mBoundTextures.clear();
    mBoundDrawFrameBuffer = 0;
    mBoundReadFrameBuffer = 0;
    mBoundRenderBuffer = 0;
    // Mirror the real GL context defaults here, not what RenderSystem::initialize()
    // is about to request - otherwise its first setDepthTest(true)/setCullFace(true)
    // sees "no change" against these and never issues the actual glEnable(), leaving
    // depth testing and culling silently off for the whole run.
    mBlend = false;
    mDepthTest = false;
    mDepthMask = true;
    mDepthFunc = GL_LESS; // real GL context default
    mPolygonOffset = false;
    mPolygonOffsetFactor = 0.0f;
    mPolygonOffsetUnits = 0.0f;
    mCullFace = false;
    mCullFaceMode = GL_BACK;
    mBlendSfactor = GL_ONE;
    mBlendDfactor = GL_ZERO;
    mStencilTest = false;
    mViewport[0] = 0;
    mViewport[1] = 0;
    mViewport[2] = 0;
    mViewport[3] = 0;
    mScissorTest = false;
    mScissor[0] = 0;
    mScissor[1] = 0;
    mScissor[2] = 0;
    mScissor[3] = 0;
}

void GLStateCacheManager::bindGLBuffer(GLenum target, GLuint buffer)
{
    if (mBoundBuffers[target] != buffer)
    {
        mBoundBuffers[target] = buffer;
        glBindBuffer(target, buffer);
    }
}

void GLStateCacheManager::deleteGLBuffer(GLenum target, GLuint buffer)
{
    glDeleteBuffers(1, &buffer);
    // If this buffer was the cached binding, the driver unbinds it (reverts to
    // 0). Reset the cache so the next bindGLBuffer() issues a real bind.
    auto it = mBoundBuffers.find(target);
    if (it != mBoundBuffers.end() && it->second == buffer)
        it->second = 0;
}

void GLStateCacheManager::bindGLVertexArray(GLuint vao)
{
    if (mBoundVertexArray != vao)
    {
        mBoundVertexArray = vao;
        glBindVertexArray(vao);
        // The element array buffer binding is part of VAO state, so it just
        // changed under us to whatever this VAO remembers. Invalidate our
        // cached value to force the next bindGLBuffer() to issue a real bind.
        mBoundBuffers[GL_ELEMENT_ARRAY_BUFFER] = INVALID_BUFFER;
    }
}

void GLStateCacheManager::useGLProgram(GLuint program)
{
    if (mBoundProgram != program)
    {
        mBoundProgram = program;
        glUseProgram(program);
        ++mProgramSwitches;
    }
}

void GLStateCacheManager::bindGLTexture(GLenum target, GLuint unit, GLuint texture)
{
    auto& unitMap = mBoundTextures[unit];
    if (unitMap[target] != texture)
    {
        unitMap[target] = texture;
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(target, texture);
        ++mTextureSwitches;
    }
}

void GLStateCacheManager::deleteGLTexture(GLenum target, GLuint texture)
{
    glDeleteTextures(1, &texture);
    // Reset any cached binding referencing this texture so a reused id rebinds.
    for (auto& unit : mBoundTextures)
    {
        auto it = unit.second.find(target);
        if (it != unit.second.end() && it->second == texture)
            it->second = 0;
    }
}

void GLStateCacheManager::invalidateStateForTexture(GLuint texture)
{
    for (auto& unit : mBoundTextures)
        for (auto& kv : unit.second)
            if (kv.second == texture)
                kv.second = 0;
}

void GLStateCacheManager::bindGLFrameBuffer(GLenum target, GLuint fbo)
{
    switch (target)
    {
        case GL_FRAMEBUFFER:
            if (mBoundDrawFrameBuffer != fbo || mBoundReadFrameBuffer != fbo)
            {
                mBoundDrawFrameBuffer = fbo;
                mBoundReadFrameBuffer = fbo;
                glBindFramebuffer(GL_FRAMEBUFFER, fbo);
            }
            break;
        case GL_DRAW_FRAMEBUFFER:
            if (mBoundDrawFrameBuffer != fbo)
            {
                mBoundDrawFrameBuffer = fbo;
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
            }
            break;
        case GL_READ_FRAMEBUFFER:
            if (mBoundReadFrameBuffer != fbo)
            {
                mBoundReadFrameBuffer = fbo;
                glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
            }
            break;
        default:
            glBindFramebuffer(target, fbo);
            break;
    }
}

void GLStateCacheManager::deleteGLFrameBuffer(GLenum target, GLuint fbo)
{
    glDeleteFramebuffers(1, &fbo);
    // Deleting a bound framebuffer reverts the binding to 0 in the driver.
    if (mBoundDrawFrameBuffer == fbo) mBoundDrawFrameBuffer = 0;
    if (mBoundReadFrameBuffer == fbo) mBoundReadFrameBuffer = 0;
    (void)target;
}

void GLStateCacheManager::bindGLRenderBuffer(GLuint rbo)
{
    if (mBoundRenderBuffer != rbo)
    {
        mBoundRenderBuffer = rbo;
        glBindRenderbuffer(GL_RENDERBUFFER, rbo);
    }
}

void GLStateCacheManager::deleteGLRenderBuffer(GLuint rbo)
{
    glDeleteRenderbuffers(1, &rbo);
    if (mBoundRenderBuffer == rbo) mBoundRenderBuffer = 0;
}

void GLStateCacheManager::setGLViewport(GLint x, GLint y, GLsizei width, GLsizei height)
{
    if (mViewport[0] != x || mViewport[1] != y || mViewport[2] != width || mViewport[3] != height)
    {
        mViewport[0] = x;
        mViewport[1] = y;
        mViewport[2] = width;
        mViewport[3] = height;
        glViewport(x, y, width, height);
    }
}

void GLStateCacheManager::setScissorTest(bool enabled)
{
    if (mScissorTest != enabled)
    {
        mScissorTest = enabled;
        if (enabled) glEnable(GL_SCISSOR_TEST);
        else glDisable(GL_SCISSOR_TEST);
    }
}

void GLStateCacheManager::setGLScissor(GLint x, GLint y, GLsizei width, GLsizei height)
{
    if (mScissor[0] != x || mScissor[1] != y || mScissor[2] != width || mScissor[3] != height)
    {
        mScissor[0] = x;
        mScissor[1] = y;
        mScissor[2] = width;
        mScissor[3] = height;
        glScissor(x, y, width, height);
    }
}

void GLStateCacheManager::setDepthMask(bool enabled)
{
    if (mDepthMask != enabled)
    {
        mDepthMask = enabled;
        glDepthMask(enabled ? GL_TRUE : GL_FALSE);
    }
}

void GLStateCacheManager::setDepthTest(bool enabled)
{
    if (mDepthTest != enabled)
    {
        mDepthTest = enabled;
        if (enabled) glEnable(GL_DEPTH_TEST);
        else glDisable(GL_DEPTH_TEST);
    }
}

void GLStateCacheManager::setDepthFunc(GLenum func)
{
    if (mDepthFunc != func)
    {
        mDepthFunc = func;
        glDepthFunc(func);
    }
}

void GLStateCacheManager::setPolygonOffset(bool enabled, float factor, float units)
{
    if (mPolygonOffset != enabled)
    {
        mPolygonOffset = enabled;
        if (enabled) glEnable(GL_POLYGON_OFFSET_FILL);
        else glDisable(GL_POLYGON_OFFSET_FILL);
    }
    if (enabled && (mPolygonOffsetFactor != factor || mPolygonOffsetUnits != units))
    {
        mPolygonOffsetFactor = factor;
        mPolygonOffsetUnits = units;
        glPolygonOffset(factor, units);
    }
}

void GLStateCacheManager::setCullFace(bool enabled)
{
    if (mCullFace != enabled)
    {
        mCullFace = enabled;
        if (enabled) glEnable(GL_CULL_FACE);
        else glDisable(GL_CULL_FACE);
    }
}

void GLStateCacheManager::setCullFaceMode(GLenum mode)
{
    if (mCullFaceMode != mode)
    {
        mCullFaceMode = mode;
        glCullFace(mode);
    }
}

void GLStateCacheManager::setBlend(bool enabled)
{
    if (mBlend != enabled)
    {
        mBlend = enabled;
        if (enabled) glEnable(GL_BLEND);
        else glDisable(GL_BLEND);
    }
}

void GLStateCacheManager::setBlendFunc(GLenum sfactor, GLenum dfactor)
{
    if (mBlendSfactor != sfactor || mBlendDfactor != dfactor)
    {
        mBlendSfactor = sfactor;
        mBlendDfactor = dfactor;
        glBlendFunc(sfactor, dfactor);
    }
}

void GLStateCacheManager::clearStateCache()
{
    initializeCache();
}

void GLStateCacheManager::setStencilTest(bool enabled)
{
    if (mStencilTest != enabled)
    {
        mStencilTest = enabled;
        if (enabled) glEnable(GL_STENCIL_TEST);
        else         glDisable(GL_STENCIL_TEST);
    }
}

void GLStateCacheManager::setColorWrite(bool r, bool g, bool b, bool a)
{
    glColorMask(r ? GL_TRUE : GL_FALSE, g ? GL_TRUE : GL_FALSE,
                b ? GL_TRUE : GL_FALSE, a ? GL_TRUE : GL_FALSE);
}

} // namespace Aurora
