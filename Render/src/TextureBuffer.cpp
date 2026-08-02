/** ****************************************************************************
  TextureBuffer implementation.
**************************************************************************** */
#include "Aurora/TextureBuffer.h"

namespace Aurora
{

void TextureBuffer::bindToFramebuffer(GLenum attachment) const
{
    if (mLayer >= 0)
        glFramebufferTextureLayer(GL_FRAMEBUFFER, attachment, mTextureID, mLevel, mLayer);
    else
        glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, mFaceTarget, mTextureID, mLevel);
}

} // namespace Aurora
