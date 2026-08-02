/** ****************************************************************************
  CascadedShadowMap implementation.
**************************************************************************** */
#include "Aurora/Shadow/CascadedShadowMap.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Log.h"
#include <algorithm>
#include <cstring>

namespace Aurora
{

CascadedShadowMap::CascadedShadowMap()
    : mArray(nullptr), mResolution(0), mNumCascades(0), mBlendBand(0.15f)
{
    std::memset(mSplitDepthsViewSpace, 0, sizeof(mSplitDepthsViewSpace));
    // Near cascades get the full 5x5 kernel, far ones step down - see the
    // header comment on getPcfRadius/setPcfRadius.
    for (int i = 0; i < MAX_CASCADES; ++i)
        mPcfRadius[i] = (i < 2) ? 2 : 1;
}

CascadedShadowMap::~CascadedShadowMap()
{
    // GL resources are freed explicitly via release() while the context is
    // still alive - same convention as Texture/FrameBufferObject.
}

bool CascadedShadowMap::create(int resolution, int numCascades, PixelFormat depthFormat)
{
    if (numCascades < 1 || numCascades > MAX_CASCADES)
    {
        Log::error("CascadedShadowMap::create: numCascades %d out of range [1,%d]", numCascades, MAX_CASCADES);
        return false;
    }

    mResolution = resolution;
    mNumCascades = numCascades;

    mArray = new Texture("cascadedShadowMap", TEX_TYPE_2D_ARRAY);
    if (!mArray->createDepthArrayBuffer(resolution, resolution, numCascades, depthFormat))
    {
        delete mArray;
        mArray = nullptr;
        return false;
    }

    mFBO.create();
    return true;
}

void CascadedShadowMap::release()
{
    mFBO.release();
    if (mArray)
    {
        mArray->release();
        delete mArray;
        mArray = nullptr;
    }
}

void CascadedShadowMap::beginCascade(RenderSystem& rs, int index, const CascadeFitResult& fit)
{
    mCascades[index] = fit;

    TextureBuffer layer(mArray->getHandle(), /*level=*/0, /*layer=*/index, mResolution, mResolution);
    mFBO.attachDepth(layer);
    mFBO.setNoColourBuffer();
    mFBO.bind();
    if (!mFBO.checkComplete())
        Log::error("CascadedShadowMap::beginCascade: FBO incomplete for cascade %d", index);

    rs.setViewport(0, 0, mResolution, mResolution);
    rs.setProjection(fit.projMatrix);
    rs.setView(fit.viewMatrix);
    rs.clear(/*colour=*/false, /*depth=*/true, /*stencil=*/false);
}

void CascadedShadowMap::endCascade(RenderSystem&)
{
    // Nothing to unwind today - the next beginCascade() (or the caller's own
    // rs.setRenderTarget() back to the main scene target) rebinds whatever
    // it needs. Kept as a paired call for symmetry/readability at call
    // sites and in case a future cascade technique needs teardown here.
}

void CascadedShadowMap::setSplitDepths(const float* viewSpaceSplits, int count)
{
    int n = std::min(count, MAX_CASCADES + 1);
    for (int i = 0; i < n; ++i)
        mSplitDepthsViewSpace[i] = viewSpaceSplits[i];
}

} // namespace Aurora
