/** ****************************************************************************
  RenderPipeline implementation.
**************************************************************************** */
#include "Aurora/RenderPipeline.h"
#include "Aurora/RenderQueue.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/GBuffer.h"
#include "Aurora/RenderTexture.h"
#include "Aurora/PostProcess.h"
#include "Aurora/Material.h"
#include "Aurora/Texture.h"
#include "Aurora/Light.h"

namespace Aurora
{

void ForwardPipeline::render(RenderSystem& rs, RenderQueue& queue)
{
    for (const RenderQueueItem& item : queue.getOpaque())
    {
        rs.setModel(item.worldMatrix);
        rs.renderSubMesh(item.subMesh, item.material);
    }
    for (const RenderQueueItem& item : queue.getTransparent())
    {
        rs.setModel(item.worldMatrix);
        rs.renderSubMesh(item.subMesh, item.material);
    }
}

// ===========================================================================
// DeferredPipeline
// ===========================================================================

DeferredPipeline::DeferredPipeline()
    : mGBuffer(nullptr), mHDRAccum(nullptr), mLightingPass(nullptr),
      mAmbient(0.03f, 0.03f, 0.04f), mWidth(0), mHeight(0)
{
    // Reuses the same fullscreen-triangle vertex shader as PostProcessChain
    // (gl_VertexID trick, no vertex buffer) - apps using DeferredPipeline
    // are expected to already ship pp_fullscreen.vert if they also use post-
    // process (almost always true), plus their own deferred_light.frag.
    mLightingPass = new FullscreenPass("pp_fullscreen.vert", "deferred_light.frag");
    Pass* pass = mLightingPass->getPass();
    pass->addTextureUnit(0, nullptr, "uAlbedoTex");
    pass->addTextureUnit(1, nullptr, "uNormalTex");
    pass->addTextureUnit(2, nullptr, "uDepthTex");
    // Every light's contribution accumulates on top of the previous one.
    pass->setSceneBlending(SBF_ONE, SBF_ONE);
}

DeferredPipeline::~DeferredPipeline()
{
    if (mGBuffer) { mGBuffer->release(); delete mGBuffer; }
    if (mHDRAccum) { mHDRAccum->release(); delete mHDRAccum; }
    delete mLightingPass;
}

void DeferredPipeline::resize(int width, int height)
{
    if (width <= 0 || height <= 0) return;
    if (width == mWidth && height == mHeight) return;

    if (mGBuffer) { mGBuffer->release(); delete mGBuffer; }
    mGBuffer = new GBuffer("deferred_gbuffer", width, height);
    mGBuffer->create();

    if (mHDRAccum) { mHDRAccum->release(); delete mHDRAccum; }
    mHDRAccum = new RenderTexture("deferred_hdr", width, height, PF_RGBA16F, /*depthBuffer=*/false);
    mHDRAccum->create();

    mWidth = width;
    mHeight = height;
}

void DeferredPipeline::render(RenderSystem& rs, RenderQueue& queue)
{
    if (!mGBuffer || !mHDRAccum) return;

    // ---- Geometry pass: every opaque object writes albedo+normal+depth in
    // one go, regardless of how many lights will touch it later. ----
    rs.setRenderTarget(mGBuffer);
    rs.clear(true, true, false);
    for (const RenderQueueItem& item : queue.getOpaque())
    {
        rs.setModel(item.worldMatrix);
        rs.renderSubMesh(item.subMesh, item.material);
    }

    // ---- Lighting pass: one additive full-screen draw per light. No
    // per-object shader array to overflow - this is what makes deferred
    // scale past ForwardPipeline's AURORA_MAX_LIGHTS. ----
    rs.setRenderTarget(mHDRAccum);
    rs.setClearColor(mAmbient.x, mAmbient.y, mAmbient.z, 1.0f);
    rs.clear(true, false, false);

    Pass* pass = mLightingPass->getPass();
    pass->setTextureUnitTexture(0, mGBuffer->getAlbedoTexture());
    pass->setTextureUnitTexture(1, mGBuffer->getNormalTexture());
    pass->setTextureUnitTexture(2, mGBuffer->getDepthTexture());

    Mat4 invViewProj = (rs.getProjection() * rs.getView()).inverted();
    pass->getFragmentProgramParameters()->setNamedConstant("uInvViewProj", invViewProj.x, 16);

    for (Light* light : rs.getLights())
    {
        if (!light || !light->isVisible()) continue;

        const Vec3& pos = light->getPosition();
        const Vec3& col = light->getDiffuseColour();
        float atten[4] = { light->getRange(), light->getAttenuationConstant(),
                            light->getAttenuationLinear(), light->getAttenuationQuadratic() };

        pass->getFragmentProgramParameters()->setNamedConstant("uLightPosition", pos.x, pos.y, pos.z);
        pass->getFragmentProgramParameters()->setNamedConstant("uLightColour", col.x, col.y, col.z);
        pass->getFragmentProgramParameters()->setNamedConstant("uLightAttenuation", atten, 4);

        rs.renderFullscreenPass(pass);
    }

    // Transparent objects aren't composited yet (queue.getTransparent() is
    // ignored) - see the class comment in RenderPipeline.h.
}

Texture* DeferredPipeline::getColourTexture() const
{
    return mHDRAccum ? mHDRAccum->getColourTexture() : nullptr;
}

Texture* DeferredPipeline::getDepthTexture() const
{
    return mGBuffer ? mGBuffer->getDepthTexture() : nullptr;
}

Texture* DeferredPipeline::getAlbedoTexture() const
{
    return mGBuffer ? mGBuffer->getAlbedoTexture() : nullptr;
}

} // namespace Aurora
