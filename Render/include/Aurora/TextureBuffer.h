#ifndef __Aurora_TextureBuffer_H__
#define __Aurora_TextureBuffer_H__

#include "Aurora/OpenGL.h"

namespace Aurora
{

class TextureBuffer
{
public:
    // faceTarget is GL_TEXTURE_2D for 2D textures, or one of the
    // GL_TEXTURE_CUBE_MAP_POSITIVE_X + face targets for cubemaps.
    TextureBuffer(GLuint textureId, GLenum faceTarget, GLint level, int width, int height)
        : mTextureID(textureId), mFaceTarget(faceTarget), mLevel(level), mLayer(-1),
          mWidth(width), mHeight(height) {}

    // Single layer of a GL_TEXTURE_2D_ARRAY (e.g. one cascade of a CSM depth
    // array). Attaches via glFramebufferTextureLayer instead of
    // glFramebufferTexture2D - core on GL3.3/GLES3.0/WebGL2.
    TextureBuffer(GLuint textureId, GLint level, int layer, int width, int height)
        : mTextureID(textureId), mFaceTarget(GL_TEXTURE_2D_ARRAY), mLevel(level), mLayer(layer),
          mWidth(width), mHeight(height) {}

    // Attach this surface to the currently bound framebuffer at attachment
    // (e.g. GL_COLOR_ATTACHMENT0, GL_DEPTH_ATTACHMENT).
    void bindToFramebuffer(GLenum attachment) const;

    GLuint getTextureId() const { return mTextureID; }
    GLenum getFaceTarget() const { return mFaceTarget; }
    GLint  getLevel() const { return mLevel; }
    int    getLayer() const { return mLayer; }
    int    getWidth() const { return mWidth; }
    int    getHeight() const { return mHeight; }

private:
    GLuint mTextureID;
    GLenum mFaceTarget;
    GLint  mLevel;
    int    mLayer;
    int    mWidth;
    int    mHeight;
};

} // namespace Aurora

#endif
