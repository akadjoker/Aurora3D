/** ****************************************************************************
  GL resource + per-frame state for cascaded shadow maps: one
  GL_TEXTURE_2D_ARRAY depth texture (sampler2DArrayShadow, hardware PCF),
  one FBO reused and re-attached per cascade via glFramebufferTextureLayer.
  Shared between ForwardPipeline and DeferredPipeline through
  RenderSystem::setShadowMap() - both read the same texture and matrices.
**************************************************************************** */
#ifndef __Aurora_CascadedShadowMap_H__
#define __Aurora_CascadedShadowMap_H__

#include "Aurora/Shadow/FocusedShadowCameraSetup.h"
#include "Aurora/Texture.h"
#include "Aurora/FrameBufferObject.h"

namespace Aurora
{

class RenderSystem;

class CascadedShadowMap
{
public:
    static const int MAX_CASCADES = 4;

    CascadedShadowMap();
    ~CascadedShadowMap();

    bool create(int resolution, int numCascades, PixelFormat depthFormat = PF_DEPTH32);
    void release();

    // Re-attaches the array texture's layer 'index' as this cascade's depth
    // target, sets viewport/projection/view to fit.{projMatrix,viewMatrix}
    // and clears the depth buffer. Caller draws shadow casters after this
    // and before endCascade().
    void beginCascade(RenderSystem& rs, int index, const CascadeFitResult& fit);
    void endCascade(RenderSystem& rs);

    // Called once per frame by Scene::updateShadowMaps() before the cascade
    // loop, so getCascadeSplitDepth() reflects this frame's PSSM split
    // points (view-space distance from the main camera) even though the
    // cascades themselves are set one at a time via beginCascade().
    void setSplitDepths(const float* viewSpaceSplits, int count);

    Texture* getShadowMapArray() const { return mArray; }
    int getNumCascades() const { return mNumCascades; }
    int getResolution() const { return mResolution; }

    const Mat4& getCascadeViewProj(int i) const { return mCascades[i].viewProjMatrix; }
    float getCascadeConstantBias(int i) const { return mCascades[i].constantBias * mConstantBiasScale; }
    float getCascadeNormalOffsetBias(int i) const { return mCascades[i].normalOffsetBias * mNormalOffsetBiasScale; }
    void setConstantBiasScale(float scale) { mConstantBiasScale = scale < 0.0f ? 0.0f : scale; }
    float getConstantBiasScale() const { return mConstantBiasScale; }
    void setNormalOffsetBiasScale(float scale) { mNormalOffsetBiasScale = scale < 0.0f ? 0.0f : scale; }
    float getNormalOffsetBiasScale() const { return mNormalOffsetBiasScale; }
    // Decoded back out of projMatrix (an Ortho matrix) for debug HUDs -
    // CascadeFitResult itself doesn't keep near/far as separate floats.
    float getCascadeNearClip(int i) const
    {
        const Mat4& p = mCascades[i].projMatrix;
        float fMinusN = -2.0f / p.x[10];
        float fPlusN = -p.x[14] * fMinusN;
        return (fPlusN - fMinusN) * 0.5f;
    }
    float getCascadeFarClip(int i) const
    {
        const Mat4& p = mCascades[i].projMatrix;
        float fMinusN = -2.0f / p.x[10];
        float fPlusN = -p.x[14] * fMinusN;
        return (fPlusN + fMinusN) * 0.5f;
    }
    // Splits[0..numCascades] in main-camera view-space depth - splits[i] is
    // where cascade i starts, splits[i+1] where it ends.
    float getSplitDepth(int i) const { return mSplitDepthsViewSpace[i]; }

    // Width of the cross-fade zone at each split boundary, as a fraction of
    // that cascade's own depth range (0 = hard cut, ~0.1-0.2 = smooth blend
    // matching Ogre-Next's splitBlend default).
    float getBlendBandFraction() const { return mBlendBand; }
    void setBlendBandFraction(float f) { mBlendBand = f; }

private:
    Texture* mArray;
    FrameBufferObject mFBO;
    int mResolution;
    int mNumCascades;
    CascadeFitResult mCascades[MAX_CASCADES];
    float mSplitDepthsViewSpace[MAX_CASCADES + 1];
    float mBlendBand;
    float mConstantBiasScale = 1.0f;
    float mNormalOffsetBiasScale = 1.0f;
};

} // namespace Aurora

#endif
