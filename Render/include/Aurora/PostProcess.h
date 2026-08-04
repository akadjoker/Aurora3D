/** ****************************************************************************
  Aurora post-process stack: an ordered chain of screen-space effects that
  runs between an HDR scene render and the LDR backbuffer. Each effect is
  independently toggleable (setEnabled) and owns whatever internal render
  targets it needs; the chain just ping-pongs a shared pair of full-res
  buffers between enabled effects and presents the result.

  Usage (see GrassApp for a full example):
    RenderTexture* sceneRT = ...;                 // PF_RGBA16F, with depth
    PostProcessChain chain;
    chain.resize(width, height);
    chain.addEffect(new SSAOEffect());
    chain.addEffect(new BloomEffect());
    chain.addEffect(new ToneMapEffect());
    chain.addEffect(new FXAAEffect());
    ...
    rs.setRenderTarget(sceneRT);
    rs.clear();
    rs.renderQueue(queue);                        // opaque scene, HDR linear
    chain.render(rs, sceneRT->getColourTexture(), sceneRT->getDepthTexture(), width, height);
**************************************************************************** */
#ifndef __Aurora_PostProcess_H__
#define __Aurora_PostProcess_H__

#include "Aurora/Math.h"
#include <string>
#include <vector>

namespace Aurora
{

class RenderSystem;
class RenderTexture;
class Texture;
class Material;
class Pass;

// A single fullscreen-triangle draw: one vertex/fragment shader pair loaded
// by name via FileSystem, wrapped in the usual Material/Pass so it goes
// through RenderSystem::renderFullscreenPass() like any other draw. Most
// simple effects (bright-pass, blur, tonemap, FXAA, composite) are just one
// of these; effects that need multiple steps (Bloom, SSAO) own several.
class FullscreenPass
{
public:
    // vsFile/fsFile are shader source file names resolved via
    // Aurora::FileSystem (the app must have added the right search path,
    // same convention as any other Aurora shader).
    FullscreenPass(const std::string& vsFile, const std::string& fsFile);
    ~FullscreenPass();

    Pass* getPass() const { return mPass; }

private:
    Material* mMaterial;
    Pass* mPass;
    std::string mFsProgramName;
};

// One stage in a PostProcessChain. Reads sceneColour (the previous stage's
// output, or the original HDR scene colour if this is the first enabled
// effect) and sceneDepth (always the original scene's depth buffer, for
// depth-based effects), writes into 'output'.
class PostProcessEffect
{
public:
    explicit PostProcessEffect(const std::string& name) : mName(name), mEnabled(true) {}
    virtual ~PostProcessEffect() {}

    void setEnabled(bool enabled) { mEnabled = enabled; }
    bool isEnabled() const { return mEnabled; }
    const std::string& getName() const { return mName; }

    // (Re)allocates internal render targets for the given size. Called by
    // the chain once up front and again on every resize.
    virtual void resize(int width, int height) = 0;

    virtual void apply(RenderSystem& rs, Texture* sceneColour, Texture* sceneDepth, RenderTexture* output) = 0;

protected:
    std::string mName;
    bool mEnabled;
};

// HDR -> LDR: ACES filmic tonemap + gamma (linear -> sRGB) encode. Almost
// always wanted as the last HDR-space stage; leaving it disabled means raw
// HDR values get hard-clamped by whatever presents next.
class ToneMapEffect : public PostProcessEffect
{
public:
    ToneMapEffect();
    ~ToneMapEffect() override;

    void setExposure(float exposure) { mExposure = exposure; }
    float getExposure() const { return mExposure; }

    void resize(int width, int height) override;
    void apply(RenderSystem& rs, Texture* sceneColour, Texture* sceneDepth, RenderTexture* output) override;

private:
    FullscreenPass* mPass;
    float mExposure;
};

// Bright-pass threshold -> separable gaussian blur -> additive composite.
// Runs entirely in HDR space, before ToneMapEffect.
class BloomEffect : public PostProcessEffect
{
public:
    BloomEffect();
    ~BloomEffect() override;

    void setThreshold(float t) { mThreshold = t; }
    float getThreshold() const { return mThreshold; }
    void setIntensity(float i) { mIntensity = i; }
    float getIntensity() const { return mIntensity; }

    void resize(int width, int height) override;
    void apply(RenderSystem& rs, Texture* sceneColour, Texture* sceneDepth, RenderTexture* output) override;

private:
    FullscreenPass* mBrightPass;
    FullscreenPass* mBlurPass;
    FullscreenPass* mCompositePass;
    RenderTexture* mBrightRT;
    RenderTexture* mBlurA;
    RenderTexture* mBlurB;
    float mThreshold;
    float mIntensity;

    void releaseTargets();
};

// Depth-only screen-space ambient occlusion: reconstructs view-space
// position from the scene depth buffer and derives a per-pixel normal from
// its screen-space derivatives (no G-buffer normal target exists in the
// forward pipeline yet). Darkens the already-lit scene colour, which is an
// approximation - once a deferred G-buffer exists this can sample a real
// normal buffer instead for more accurate results.
class SSAOEffect : public PostProcessEffect
{
public:
    SSAOEffect();
    ~SSAOEffect() override;

    void setRadius(float r) { mRadius = r; }
    float getRadius() const { return mRadius; }
    void setBias(float b) { mBias = b; }
    float getBias() const { return mBias; }
    void setIntensity(float i) { mIntensity = i; }
    float getIntensity() const { return mIntensity; }

    void resize(int width, int height) override;
    void apply(RenderSystem& rs, Texture* sceneColour, Texture* sceneDepth, RenderTexture* output) override;

private:
    FullscreenPass* mSsaoPass;
    FullscreenPass* mBlurPass;
    FullscreenPass* mCompositePass;
    RenderTexture* mRawAO;
    RenderTexture* mBlurredAO;
    Texture* mNoiseTexture;
    std::vector<Vec3> mKernel;
    float mRadius;
    float mBias;
    float mIntensity;

    void releaseTargets();
};

// Single-pass luma-edge antialiasing (FXAA), applied last on the LDR image.
class FXAAEffect : public PostProcessEffect
{
public:
    FXAAEffect();
    ~FXAAEffect() override;

    void resize(int width, int height) override;
    void apply(RenderSystem& rs, Texture* sceneColour, Texture* sceneDepth, RenderTexture* output) override;

private:
    FullscreenPass* mPass;
    int mWidth, mHeight;
};

// Orchestrates an ordered list of effects between the HDR scene render and
// the window backbuffer. Disabled effects are skipped entirely (their input
// texture passes straight through to the next enabled effect).
class PostProcessChain
{
public:
    PostProcessChain();
    ~PostProcessChain();

    // width/height should match the scene RenderTexture the caller renders
    // the opaque scene into. Also resizes every effect currently in the chain.
    // Returns false and keeps the previous valid ping/pong targets if the
    // requested targets cannot be created completely.
    bool resize(int width, int height);

    // Takes ownership.
    void addEffect(PostProcessEffect* effect);
    PostProcessEffect* getEffect(const std::string& name) const;
    const std::vector<PostProcessEffect*>& getEffects() const { return mEffects; }

    // Runs every enabled effect in order, then presents the final image to
    // the current window backbuffer at targetWidth x targetHeight.
    void render(RenderSystem& rs, Texture* sceneColour, Texture* sceneDepth, int targetWidth, int targetHeight);

private:
    std::vector<PostProcessEffect*> mEffects;
    int mWidth, mHeight;

    RenderTexture* mPing;
    RenderTexture* mPong;
    FullscreenPass* mPresentPass;

    void releaseTargets();
};

} // namespace Aurora

#endif
