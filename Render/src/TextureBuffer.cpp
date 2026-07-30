/** ****************************************************************************
  TextureBuffer implementation.
**************************************************************************** */
#include "Aurora/TextureBuffer.h"

namespace Aurora
{

void TextureBuffer::bindToFramebuffer(GLenum attachment) const
{
    glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, mFaceTarget, mTextureID, mLevel);
}

} // namespace Aurora
