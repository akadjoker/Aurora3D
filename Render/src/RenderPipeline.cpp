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

namespace
{
    // Swaps rs's light list to exactly this item's own pre-selected lights
    // (Scene::queueEntry -> SelectLightsForObject, LightCuller.h) right
    // before drawing it - the item is still drawn exactly once; only the
    // handful of uniforms RenderSystem::applyPass uploads for this draw
    // change. This is the "index list" technique (ported from Godot's
    // GLES3 renderer, see the lighting plan) that avoids the per-light
    // extra-draw-call cost DeferredPipeline's full-screen-per-light loop
    // and a Horde3D-style per-light volume redraw both pay.
    void ApplyItemLights(RenderSystem& rs, const RenderQueueItem& item)
    {
        rs.clearLights();
        for (int i = 0; i < item.lightCount; ++i)
            rs.addLight(item.lights[i]);
    }

    // Same per-item-uniform pattern as ApplyItemLights, for GPU skinning
    // (see MeshRenderer::setBonePalette/SkeletalAnimatorComponent) - the
    // item is still one draw call, only uBoneMatrices[] changes beforehand.
    void ApplyItemBones(RenderSystem& rs, const RenderQueueItem& item)
    {
        rs.setBonePalette(item.bonePalette, item.boneCount);
    }
}

void ForwardPipeline::render(RenderSystem& rs, RenderQueue& queue)
{
    renderOpaque(rs, queue);
    renderTransparent(rs, queue);
}

void ForwardPipeline::renderOpaque(RenderSystem& rs, RenderQueue& queue)
{
    for (const RenderQueueItem& item : queue.getOpaque())
    {
        ApplyItemLights(rs, item);
        ApplyItemBones(rs, item);
        rs.setModel(item.worldMatrix);
        rs.renderSubMesh(item.subMesh, item.material, Technique::SCHEME_FORWARD, false);
    }
}

void ForwardPipeline::renderTransparent(RenderSystem& rs, RenderQueue& queue)
{
    for (const RenderQueueItem& item : queue.getTransparent())
    {
        ApplyItemLights(rs, item);
        ApplyItemBones(rs, item);
        rs.setModel(item.worldMatrix);
        rs.renderSubMesh(item.subMesh, item.material, Technique::SCHEME_FORWARD, false);
    }
}

// ===========================================================================
// DeferredPipeline
// ===========================================================================

DeferredPipeline::DeferredPipeline()
    : mGBuffer(nullptr), mHDRAccum(nullptr), mLightingPass(nullptr),
      mAmbient(0.03f, 0.03f, 0.04f), mDebugShowCascades(false),
      mProceduralSkyEnabled(false),
      mWidth(0), mHeight(0)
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
    pass->addTextureUnit(3, nullptr, "uMaterialTex");
    // Every light's contribution accumulates on top of the previous one.
    pass->setSceneBlending(SBF_ONE, SBF_ONE);
}

DeferredPipeline::~DeferredPipeline()
{
    if (mGBuffer) { mGBuffer->release(); delete mGBuffer; }
    if (mHDRAccum) { mHDRAccum->release(); delete mHDRAccum; }
    delete mLightingPass;
}

bool DeferredPipeline::resize(int width, int height)
{
    if (width <= 0 || height <= 0) return false;
    if (width == mWidth && height == mHeight && mGBuffer && mHDRAccum) return true;

    // Allocate first and replace the live targets only after both FBOs are
    // complete.  This prevents resize/allocation failures from leaving the
    // renderer bound to half-created targets and producing one GL error per
    // draw call.
    GBuffer* newGBuffer = new GBuffer("deferred_gbuffer", width, height);
    if (!newGBuffer->create())
    {
        newGBuffer->release();
        delete newGBuffer;
        return false;
    }

    RenderTexture* newHDRAccum = new RenderTexture("deferred_hdr", width, height, PF_RGBA16F, /*depthBuffer=*/false);
    if (!newHDRAccum->create())
    {
        newHDRAccum->release();
        delete newHDRAccum;
        newGBuffer->release();
        delete newGBuffer;
        return false;
    }

    if (mGBuffer) { mGBuffer->release(); delete mGBuffer; }
    if (mHDRAccum) { mHDRAccum->release(); delete mHDRAccum; }
    mGBuffer = newGBuffer;
    mHDRAccum = newHDRAccum;

    mWidth = width;
    mHeight = height;
    return true;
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
        // The G-buffer vertex shader needs the same per-object palette as
        // forward rendering. Omitting this drew animated meshes in bind pose
        // whenever the pipeline changed to deferred.
        ApplyItemBones(rs, item);
        rs.setModel(item.worldMatrix);
        rs.renderSubMesh(item.subMesh, item.material, Technique::SCHEME_GBUFFER, false);
    }

    // ---- Lighting pass: one additive full-screen draw per light. No
    // per-object shader array to overflow - this is what makes deferred
    // scale past ForwardPipeline's AURORA_MAX_LIGHTS. ----
    rs.setRenderTarget(mHDRAccum);
    // Ambient is lighting, not a framebuffer background colour. Starting
    // from the ambient RGB directly made every pixel grey regardless of its
    // material albedo and washed out shadow contrast.
    rs.setClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    rs.clear(true, false, false);

    Pass* pass = mLightingPass->getPass();
    pass->setTextureUnitTexture(0, mGBuffer->getAlbedoTexture());
    pass->setTextureUnitTexture(1, mGBuffer->getNormalTexture());
    pass->setTextureUnitTexture(2, mGBuffer->getDepthTexture());
    pass->setTextureUnitTexture(3, mGBuffer->getMaterialTexture());

    Mat4 invViewProj = (rs.getProjection() * rs.getView()).inverted();
    pass->getFragmentProgramParameters()->setNamedConstant("uInvViewProj", invViewProj.x, 16);
    pass->getFragmentProgramParameters()->setNamedConstant(
        "uAmbientColour", mAmbient.x, mAmbient.y, mAmbient.z);
    pass->getFragmentProgramParameters()->setNamedConstant(
        "uDebugShowCascades", mDebugShowCascades ? 1.0f : 0.0f);

    // The procedural sky follows the Scene sun directly, matching Razor3D's
    // lightweight set_light_dir() path: no environment rebuild is required.
    const Light* sun = rs.getSunLight();
    const Vec3 sunDirection = sun ? sun->getDirection() : Vec3(0.0f, -1.0f, 0.0f);
    pass->getFragmentProgramParameters()->setNamedConstant(
        "uSunDirection", sunDirection.x, sunDirection.y, sunDirection.z);
    pass->getFragmentProgramParameters()->setNamedConstant(
        "uSunVisible", (sun && sun->isVisible()) ? 1.0f : 0.0f);
    pass->getFragmentProgramParameters()->setNamedConstant(
        "uProceduralSkyEnabled", mProceduralSkyEnabled ? 1.0f : 0.0f);

    // One ambient pass, independent of the number of lights. The shader
    // multiplies it by G-buffer albedo; the following additive light passes
    // contribute direct lighting only.
    pass->getFragmentProgramParameters()->setNamedConstant("uLightType", -1.0f);
    rs.renderFullscreenPass(pass);

    const auto renderLight = [&](const Light* light)
    {
        if (!light || !light->isVisible()) return;

        const Vec3& pos = (light->getType() == LT_DIRECTIONAL) ? -light->getDirection() : light->getPosition();
        const Vec3& dir = light->getDirection();
        const Vec3& col = light->getDiffuseColour();
        const Vec3& spec = light->getSpecularColour();
        float atten[4] = { light->getRange(), light->getAttenuationConstant(),
                            light->getAttenuationLinear(), light->getAttenuationQuadratic() };
        float spotCos[2] = { std::cos(degToRad(light->getSpotlightInnerAngle())),
                              std::cos(degToRad(light->getSpotlightOuterAngle())) };

        // Type/direction/specular/spot cone - deferred didn't distinguish
        // point/spot/directional at all before this (every light shaded as
        // a plain point light); see deferred_light.frag for the matching
        // shading logic. No live (non-Deprecated) demo currently sets
        // rs.setRenderPipeline(new DeferredPipeline()), so this is
        // compile-verified only, not visually confirmed this session.
        pass->getFragmentProgramParameters()->setNamedConstant("uLightPosition", pos.x, pos.y, pos.z);
        pass->getFragmentProgramParameters()->setNamedConstant("uLightDirection", dir.x, dir.y, dir.z);
        pass->getFragmentProgramParameters()->setNamedConstant("uLightColour", col.x, col.y, col.z);
        pass->getFragmentProgramParameters()->setNamedConstant("uLightSpecular", spec.x, spec.y, spec.z);
        pass->getFragmentProgramParameters()->setNamedConstant("uLightAttenuation", atten, 4);
        pass->getFragmentProgramParameters()->setNamedConstant("uLightType", static_cast<float>(light->getType()));
        pass->getFragmentProgramParameters()->setNamedConstant("uLightSpotCos", spotCos, 2);

        rs.renderFullscreenPass(pass);
    };

    // Scene keeps its directional sun separate from the local-light list so
    // it cannot consume one of the per-object Forward light slots. Deferred
    // must submit it explicitly, once, before point/spot effect lights.
    renderLight(rs.getSunLight());
    for (Light* light : rs.getLights())
        if (light != rs.getSunLight())
            renderLight(light);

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

Texture* DeferredPipeline::getMaterialTexture() const
{
    return mGBuffer ? mGBuffer->getMaterialTexture() : nullptr;
}

} // namespace Aurora
