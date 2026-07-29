/** ****************************************************************************
  GL state cache manager to minimise redundant state changes.
**************************************************************************** */
#ifndef __GLStateCacheManager_H__
#define __GLStateCacheManager_H__

#include "Aurora/OpenGL.h"
#include <map>

namespace Aurora
{

class GLStateCacheManager
{
public:
    static GLStateCacheManager& getSingleton()
    {
        static GLStateCacheManager inst;
        return inst;
    }

    void initializeCache();

    void bindGLBuffer(GLenum target, GLuint buffer);
    void bindGLVertexArray(GLuint vao);
    void useGLProgram(GLuint program);
    void bindGLTexture(GLenum target, GLuint unit, GLuint texture);
    void setGLViewport(GLint x, GLint y, GLsizei width, GLsizei height);
    void setDepthMask(bool enabled);
    void setDepthTest(bool enabled);
    void setCullFace(bool enabled);
    void setCullFaceMode(GLenum mode);
    void setBlend(bool enabled);
    void setBlendFunc(GLenum sfactor, GLenum dfactor);

    void clearStateCache();

private:
    GLStateCacheManager() {}

    GLuint mBoundVertexArray;
    GLuint mBoundProgram;
    std::map<GLenum, GLuint> mBoundBuffers;
    std::map<GLuint, std::map<GLenum, GLuint>> mBoundTextures;
    GLint mViewport[4];
    bool mDepthMask;
    bool mDepthTest;
    bool mCullFace;
    GLenum mCullFaceMode;
    bool mBlend;
    GLenum mBlendSfactor;
    GLenum mBlendDfactor;
};

} // namespace Aurora

#endif
