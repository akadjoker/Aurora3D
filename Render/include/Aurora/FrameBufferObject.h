#ifndef __Aurora_FrameBufferObject_H__
#define __Aurora_FrameBufferObject_H__

#include "Aurora/OpenGL.h"
#include "Aurora/TextureBuffer.h"

namespace Aurora
{

class FrameBufferObject
{
public:
    FrameBufferObject() : mFBO(0), mWidth(0), mHeight(0) {}
    ~FrameBufferObject() {}   

    // Create the framebuffer object (does not attach anything yet).
    void create();

    // Release the GL framebuffer through the state cache. Idempotent.
    void release();

    // Attach a colour surface at GL_COLOR_ATTACHMENT0 + index. Binds the FBO.
    void attachColour(const TextureBuffer& surface, unsigned int index = 0);
    // Enables simultaneous fragment shader output to GL_COLOR_ATTACHMENT0..
    // count-1 (glDrawBuffers) - a plain FBO only writes attachment 0 by
    // default, so any multi-render-target pass (e.g. DeferredPipeline's
    // G-buffer: albedo + normal in one draw) needs this after attaching all
    // its colour surfaces.
    void setDrawBuffers(unsigned int count);
    // Attach a depth texture surface at GL_DEPTH_ATTACHMENT. Binds the FBO.
    void attachDepth(const TextureBuffer& surface);
    // Marks this FBO as depth-only (glDrawBuffer/glReadBuffer = GL_NONE) -
    // required for completeness on some drivers when no colour attachment
    // exists, e.g. shadow-map depth targets. Binds the FBO.
    void setNoColourBuffer();
    // Attach an existing depth renderbuffer at GL_DEPTH_ATTACHMENT. Binds the FBO.
    void attachDepthRenderBuffer(GLuint rbo);

    // Returns true and logs nothing when the framebuffer is complete.
    bool checkComplete() const;

    // Bind this framebuffer for drawing (via cache).
    void bind() const;
    // Bind the default framebuffer (0) via cache.
    static void unbind();

    GLuint getFBO() const { return mFBO; }
    int getWidth() const { return mWidth; }
    int getHeight() const { return mHeight; }

private:
    GLuint mFBO;
    int mWidth;
    int mHeight;
};

} // namespace Aurora

#endif
