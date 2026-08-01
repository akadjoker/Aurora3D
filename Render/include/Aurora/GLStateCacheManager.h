/** ****************************************************************************
  GL state cache manager to minimise redundant state changes.
**************************************************************************** */
#ifndef __GLStateCacheManager_H__
#define __GLStateCacheManager_H__

#include "Aurora/OpenGL.h"
#include <cstddef>
#include <map>

namespace Aurora
{

class GLStateCacheManager
{
public:
    // Sentinel meaning "we don't know what's bound" — forces the next real bind.
    static const GLuint INVALID_BUFFER = 0xFFFFFFFFu;

    static GLStateCacheManager& getSingleton()
    {
        static GLStateCacheManager inst;
        return inst;
    }

    void initializeCache();

    void bindGLBuffer(GLenum target, GLuint buffer);
    void deleteGLBuffer(GLenum target, GLuint buffer);
    void bindGLVertexArray(GLuint vao);
    void useGLProgram(GLuint program);
    void bindGLTexture(GLenum target, GLuint unit, GLuint texture);
    void deleteGLTexture(GLenum target, GLuint texture);
    // Drop any cached binding that references this texture id (Ogre parity).
    void invalidateStateForTexture(GLuint texture);

    // Counts real glUseProgram/glBindTexture calls (i.e. actual switches,
    // not every request - that's the whole point of this cache). For a
    // stats HUD; reset once per frame.
    size_t getProgramSwitches() const { return mProgramSwitches; }
    size_t getTextureSwitches() const { return mTextureSwitches; }
    void resetSwitchCounters() { mProgramSwitches = 0; mTextureSwitches = 0; }

    // Framebuffer / renderbuffer state (Ogre GL3Plus parity).
    void bindGLFrameBuffer(GLenum target, GLuint fbo);
    void deleteGLFrameBuffer(GLenum target, GLuint fbo);
    void bindGLRenderBuffer(GLuint rbo);
    void deleteGLRenderBuffer(GLuint rbo);

    void setGLViewport(GLint x, GLint y, GLsizei width, GLsizei height);
    // Clips both drawing and clear() to this rect - needed whenever more than
    // one Viewport shares a RenderTarget (split-screen, etc). Call
    // setScissorTest(false) to go back to affecting the whole target.
    void setScissorTest(bool enabled);
    void setGLScissor(GLint x, GLint y, GLsizei width, GLsizei height);
    void setDepthMask(bool enabled);
    void setDepthTest(bool enabled);
    void setDepthFunc(GLenum func);
    void setPolygonOffset(bool enabled, float factor = 0.0f, float units = 0.0f);
    void setCullFace(bool enabled);
    void setCullFaceMode(GLenum mode);
    void setBlend(bool enabled);
    void setBlendFunc(GLenum sfactor, GLenum dfactor);

    void setStencilTest(bool enabled);
    // Directly calls glColorMask — no caching (called rarely, correctness matters more).
    void setColorWrite(bool r, bool g, bool b, bool a);

    void clearStateCache();

private:
    GLStateCacheManager() {}

    bool mInitialized = false;
    size_t mProgramSwitches = 0;
    size_t mTextureSwitches = 0;

    GLuint mBoundVertexArray;
    GLuint mBoundProgram;
    std::map<GLenum, GLuint> mBoundBuffers;
    std::map<GLuint, std::map<GLenum, GLuint>> mBoundTextures;
    GLuint mBoundDrawFrameBuffer;
    GLuint mBoundReadFrameBuffer;
    GLuint mBoundRenderBuffer;
    GLint mViewport[4];
    bool mScissorTest;
    GLint mScissor[4];
    bool mDepthMask;
    bool mDepthTest;
    GLenum mDepthFunc;
    bool mPolygonOffset;
    float mPolygonOffsetFactor;
    float mPolygonOffsetUnits;
    bool mCullFace;
    GLenum mCullFaceMode;
    bool mBlend;
    GLenum mBlendSfactor;
    GLenum mBlendDfactor;
    bool mStencilTest;
};

} // namespace Aurora

#endif
