/** ****************************************************************************
  Geometry buffer render target for DeferredPipeline: opaque objects write
  PBR surface data into three colour attachments in a single
  geometry pass, plus a depth texture the lighting pass uses to reconstruct
  world position. Mirrors RenderTexture's shape but with multiple colour
  attachments (MRT).
**************************************************************************** */
#ifndef __Aurora_GBuffer_H__
#define __Aurora_GBuffer_H__

#include "Aurora/RenderTarget.h"
#include "Aurora/FrameBufferObject.h"
#include <string>

namespace Aurora
{

class Texture;

class GBuffer : public RenderTarget
{
public:
    GBuffer(const std::string& name, int width, int height);
    ~GBuffer();

    bool create();

    // Release all GL objects owned by this target (FBO + textures). Called
    // by the owner while the GL context is alive.
    void release();

    void bind() override;
    void unbind() override;

    Texture* getAlbedoTexture() const { return mAlbedo; }
    Texture* getNormalTexture() const { return mNormal; }
    Texture* getMaterialTexture() const { return mMaterial; }
    Texture* getDepthTexture() const { return mDepth; }

private:
    FrameBufferObject mFBO;
    Texture* mAlbedo;
    Texture* mNormal;
    Texture* mMaterial;
    Texture* mDepth;
};

} // namespace Aurora

#endif
