/** ****************************************************************************
  Strategy interface so a Scene (or a demo) can pick forward/deferred/whatever
  without RenderSystem or scene-walking code caring which one is active.
  RenderSystem owns exactly one RenderPipeline at a time (default: Forward).
**************************************************************************** */
#ifndef __Aurora_RenderPipeline_H__
#define __Aurora_RenderPipeline_H__

#include "Aurora/Math.h"
#include <string>

namespace Aurora
{

class RenderSystem;
class RenderQueue;
class GBuffer;
class RenderTexture;
class FullscreenPass;
class Texture;

class RenderPipeline
{
public:
    virtual ~RenderPipeline() {}

    // Consumes a filled RenderQueue and issues the actual draw calls via rs.
    virtual void render(RenderSystem& rs, RenderQueue& queue) = 0;

    // Optional two-part form, for callers that must inject a pass between the
    // opaque and transparent halves - a depth-tested sky is the reason this
    // exists (it has to be occluded by opaque geometry, yet still be visible
    // *behind* transparent surfaces like water). Pipelines that can't be
    // split usefully (deferred, whose lighting resolve spans both) leave
    // canSplit() false and callers fall back to plain render().
    virtual bool canSplit() const { return false; }
    virtual void renderOpaque(RenderSystem& rs, RenderQueue& queue) { render(rs, queue); }
    virtual void renderTransparent(RenderSystem&, RenderQueue&) {}
};

// Classic single-pass-per-object-per-Pass forward renderer: draws opaques,
// then transparents (queue is expected to already be sorted back-to-front).
// Multi-pass materials (additive lighting, stencil shadow, outline, ...) just
// work, since RenderSystem::renderSubMesh() iterates every Pass of the
// Technique. Lights are pushed into the shader as a fixed-size uniform array
// (see AURORA_MAX_LIGHTS) - cheap, but caps how many lights any one object
// can be affected by in a single pass.
class ForwardPipeline : public RenderPipeline
{
public:
    void render(RenderSystem& rs, RenderQueue& queue) override;

    bool canSplit() const override { return true; }
    void renderOpaque(RenderSystem& rs, RenderQueue& queue) override;
    void renderTransparent(RenderSystem& rs, RenderQueue& queue) override;
};

// Deferred renderer: one geometry pass writes every opaque object's albedo +
// world-space normal into a GBuffer (MRT), then one additive full-screen
// pass per active light (RenderSystem::getLights(), no per-object cap - a
// light either draws or it doesn't, there's no shader array to overflow)
// accumulates lighting into an HDR colour target. Transparent objects are
// not composited by this pipeline yet (queue.getTransparent() is ignored) -
// a real implementation would forward-shade them on top, sharing the
// GBuffer's depth so they still occlude/get-occluded correctly.
//
// Owns all of its intermediate render targets; callers read the final image
// back via getColourTexture()/getDepthTexture() (e.g. to feed a
// PostProcessChain) rather than via RenderSystem::setRenderTarget(), which
// this pipeline ignores - the geometry/lighting passes always target its own
// GBuffer/HDR accumulation buffer.
class DeferredPipeline : public RenderPipeline
{
public:
    DeferredPipeline();
    ~DeferredPipeline() override;

    // (Re)allocates the GBuffer + HDR accumulation buffer. Call once up
    // front and again on every resize.
    // Returns false without discarding the last valid targets when the GPU
    // cannot allocate a complete framebuffer for the requested size.
    bool resize(int width, int height);

    // Flat fill light so surfaces facing away from every light aren't pure
    // black; there's no separate ambient/GI pass.
    void setAmbientColour(const Vec3& colour) { mAmbient = colour; }
    void setDebugShowCascades(bool show) { mDebugShowCascades = show; }
    bool getDebugShowCascades() const { return mDebugShowCascades; }
    void setProceduralSkyEnabled(bool enabled) { mProceduralSkyEnabled = enabled; }
    bool getProceduralSkyEnabled() const { return mProceduralSkyEnabled; }

    void render(RenderSystem& rs, RenderQueue& queue) override;

    Texture* getColourTexture() const;
    Texture* getDepthTexture() const;
    // Raw G-buffer albedo, pre-lighting - mainly a debugging aid (visualize
    // geometry-pass coverage without any lighting in the way).
    Texture* getAlbedoTexture() const;
    // Raw emissive.rgb + AO G-buffer attachment for material-editor and
    // renderer diagnostics.
    Texture* getMaterialTexture() const;

private:
    GBuffer* mGBuffer;
    RenderTexture* mHDRAccum;
    FullscreenPass* mLightingPass;
    Vec3 mAmbient;
    bool mDebugShowCascades;
    bool mProceduralSkyEnabled;
    int mWidth, mHeight;
};

} // namespace Aurora

#endif
