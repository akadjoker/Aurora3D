/** ****************************************************************************
  GLStateCacheManager implementation.
**************************************************************************** */
#include "Aurora/GLStateCacheManager.h"

namespace Aurora
{

void GLStateCacheManager::initializeCache()
{
    mBoundVertexArray = 0;
    mBoundProgram = 0;
    mBoundBuffers.clear();
    mBoundTextures.clear();
    mBlend = false;
    mDepthTest = true;
    mDepthMask = true;
    mCullFace = true;
    mCullFaceMode = GL_BACK;
    mBlendSfactor = GL_ONE;
    mBlendDfactor = GL_ZERO;
    mViewport[0] = 0;
    mViewport[1] = 0;
    mViewport[2] = 0;
    mViewport[3] = 0;
}

void GLStateCacheManager::bindGLBuffer(GLenum target, GLuint buffer)
{
    if (mBoundBuffers[target] != buffer)
    {
        mBoundBuffers[target] = buffer;
        glBindBuffer(target, buffer);
    }
}

void GLStateCacheManager::bindGLVertexArray(GLuint vao)
{
    if (mBoundVertexArray != vao)
    {
        mBoundVertexArray = vao;
        glBindVertexArray(vao);
    }
}

void GLStateCacheManager::useGLProgram(GLuint program)
{
    if (mBoundProgram != program)
    {
        mBoundProgram = program;
        glUseProgram(program);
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
    }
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

} // namespace Aurora
