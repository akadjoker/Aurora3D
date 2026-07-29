/** ****************************************************************************
  Aurora-style DepthBuffer / FBO render target.
**************************************************************************** */
#ifndef __DepthBuffer_H__
#define __DepthBuffer_H__

#include "Aurora/OpenGL.h"

namespace Aurora
{

class Texture;

class DepthBuffer
{
public:
    DepthBuffer(int width, int height, bool createTexture = false);
    ~DepthBuffer();

    bool create();
    void bind();
    void unbind();

    GLuint getFBO() const { return mFBO; }
    GLuint getDepthHandle() const { return mDepthHandle; }
    Texture* getDepthTexture() const { return mDepthTexture; }

    int getWidth() const { return mWidth; }
    int getHeight() const { return mHeight; }

private:
    int mWidth, mHeight;
    bool mCreateTexture;
    GLuint mFBO;
    GLuint mDepthHandle;
    GLuint mColourHandle;
    Texture* mDepthTexture;
};

} // namespace Aurora

#endif
