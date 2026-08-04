/** ****************************************************************************
  Aurora post-process stack implementation.
**************************************************************************** */
#include "Aurora/PostProcess.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/RenderTexture.h"
#include "Aurora/Texture.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Log.h"
#include <cstdlib>
#include <cstdio>

namespace Aurora
{

// ===========================================================================
// FullscreenPass
// ===========================================================================

static int gFullscreenPassSeq = 0;

FullscreenPass::FullscreenPass(const std::string& vsFile, const std::string& fsFile)
    : mMaterial(nullptr), mPass(nullptr)
{
    int seq = gFullscreenPassSeq++;

    GpuProgramManager& gm = GpuProgramManager::getSingleton();

    // The vertex shader is the same tiny fullscreen-triangle generator for
    // every effect - compile it once and share it across all instances.
    std::string vsProgName = "pp_vs_" + vsFile;
    if (!gm.getByName(vsProgName))
    {
        std::string vsSrc = FileSystem::getSingleton().readText(vsFile);
        if (vsSrc.empty())
            Log::error("FullscreenPass: could not read '%s'", vsFile.c_str());
        gm.createProgram(vsProgName, vsSrc, GpuProgram::VERTEX_PROGRAM);
    }

    // Fragment program is per-instance (each effect step needs its own
    // uniform/sampler state), named uniquely so multiple instances of the
    // same effect (or chain) never collide in GpuProgramManager's map.
    char nameBuf[64];
    snprintf(nameBuf, sizeof(nameBuf), "pp_fs_%d_", seq);
    mFsProgramName = std::string(nameBuf) + fsFile;

    std::string fsSrc = FileSystem::getSingleton().readText(fsFile);
    if (fsSrc.empty())
        Log::error("FullscreenPass: could not read '%s'", fsFile.c_str());
    gm.createProgram(mFsProgramName, fsSrc, GpuProgram::FRAGMENT_PROGRAM);

    char matNameBuf[64];
    snprintf(matNameBuf, sizeof(matNameBuf), "pp_material_%d", seq);
    mMaterial = new Material(matNameBuf);
    mPass = mMaterial->createTechnique()->createPass();
    mPass->setVertexProgram(vsProgName);
    mPass->setFragmentProgram(mFsProgramName);
    mPass->setDepthWrite(false);
    mPass->setDepthCheck(false);
    mPass->setCullingMode(CULL_NONE);
}

FullscreenPass::~FullscreenPass()
{
    if (mMaterial)
    {
        mMaterial->release();
        delete mMaterial;
    }
    GpuProgramManager::getSingleton().remove(mFsProgramName);
    // The shared vertex program is intentionally left registered - reused by
    // other FullscreenPass instances and cleaned up by the app's own
    // GpuProgramManager::removeAll() on shutdown.
}

// ===========================================================================
// ToneMapEffect
// ===========================================================================

ToneMapEffect::ToneMapEffect()
    : PostProcessEffect("ToneMap"), mPass(nullptr), mExposure(1.0f)
{
    mPass = new FullscreenPass("pp_fullscreen.vert", "pp_tonemap.frag");
    mPass->getPass()->addTextureUnit(0, nullptr, "uInputTex");
}

ToneMapEffect::~ToneMapEffect()
{
    delete mPass;
}

void ToneMapEffect::resize(int, int) {}

void ToneMapEffect::apply(RenderSystem& rs, Texture* sceneColour, Texture*, RenderTexture* output)
{
    rs.setRenderTarget(output);
    mPass->getPass()->setTextureUnitTexture(0, sceneColour);
    mPass->getPass()->getFragmentProgramParameters()->setNamedConstant("uExposure", mExposure);
    rs.renderFullscreenPass(mPass->getPass());
}

// ===========================================================================
// BloomEffect
// ===========================================================================

BloomEffect::BloomEffect()
    : PostProcessEffect("Bloom")
    , mBrightPass(nullptr), mBlurPass(nullptr), mCompositePass(nullptr)
    , mBrightRT(nullptr), mBlurA(nullptr), mBlurB(nullptr)
    , mThreshold(1.0f), mIntensity(0.6f)
{
    mBrightPass = new FullscreenPass("pp_fullscreen.vert", "pp_bright.frag");
    mBrightPass->getPass()->addTextureUnit(0, nullptr, "uInputTex");

    mBlurPass = new FullscreenPass("pp_fullscreen.vert", "pp_blur.frag");
    mBlurPass->getPass()->addTextureUnit(0, nullptr, "uInputTex");

    mCompositePass = new FullscreenPass("pp_fullscreen.vert", "pp_bloom_composite.frag");
    mCompositePass->getPass()->addTextureUnit(0, nullptr, "uSceneTex");
    mCompositePass->getPass()->addTextureUnit(1, nullptr, "uBloomTex");
}

BloomEffect::~BloomEffect()
{
    releaseTargets();
    delete mBrightPass;
    delete mBlurPass;
    delete mCompositePass;
}

void BloomEffect::releaseTargets()
{
    if (mBrightRT) { mBrightRT->release(); delete mBrightRT; mBrightRT = nullptr; }
    if (mBlurA) { mBlurA->release(); delete mBlurA; mBlurA = nullptr; }
    if (mBlurB) { mBlurB->release(); delete mBlurB; mBlurB = nullptr; }
}

void BloomEffect::resize(int width, int height)
{
    releaseTargets();
    int w = width / 2 > 0 ? width / 2 : 1;
    int h = height / 2 > 0 ? height / 2 : 1;
    mBrightRT = new RenderTexture("bloom_bright", w, h, PF_RGBA16F, false);
    mBrightRT->create();
    mBlurA = new RenderTexture("bloom_blur_a", w, h, PF_RGBA16F, false);
    mBlurA->create();
    mBlurB = new RenderTexture("bloom_blur_b", w, h, PF_RGBA16F, false);
    mBlurB->create();
}

void BloomEffect::apply(RenderSystem& rs, Texture* sceneColour, Texture*, RenderTexture* output)
{
    if (!mBrightRT || !mBlurA || !mBlurB) return;

    Pass* brightPass = mBrightPass->getPass();
    rs.setRenderTarget(mBrightRT);
    brightPass->setTextureUnitTexture(0, sceneColour);
    brightPass->getFragmentProgramParameters()->setNamedConstant("uThreshold", mThreshold);
    rs.renderFullscreenPass(brightPass);

    Pass* blurPass = mBlurPass->getPass();
    float texelX = 1.0f / static_cast<float>(mBrightRT->getWidth());
    float texelY = 1.0f / static_cast<float>(mBrightRT->getHeight());

    rs.setRenderTarget(mBlurA);
    blurPass->setTextureUnitTexture(0, mBrightRT->getColourTexture());
    blurPass->getFragmentProgramParameters()->setNamedConstant("uTexelSize", texelX, texelY, 0.0f);
    blurPass->getFragmentProgramParameters()->setNamedConstant("uDirection", 1.0f, 0.0f, 0.0f);
    rs.renderFullscreenPass(blurPass);

    rs.setRenderTarget(mBlurB);
    blurPass->setTextureUnitTexture(0, mBlurA->getColourTexture());
    blurPass->getFragmentProgramParameters()->setNamedConstant("uDirection", 0.0f, 1.0f, 0.0f);
    rs.renderFullscreenPass(blurPass);

    Pass* compositePass = mCompositePass->getPass();
    rs.setRenderTarget(output);
    compositePass->setTextureUnitTexture(0, sceneColour);
    compositePass->setTextureUnitTexture(1, mBlurB->getColourTexture());
    compositePass->getFragmentProgramParameters()->setNamedConstant("uBloomIntensity", mIntensity);
    rs.renderFullscreenPass(compositePass);
}

// ===========================================================================
// SSAOEffect
// ===========================================================================

static const int SSAO_KERNEL_SIZE = 16;

SSAOEffect::SSAOEffect()
    : PostProcessEffect("SSAO")
    , mSsaoPass(nullptr), mBlurPass(nullptr), mCompositePass(nullptr)
    , mRawAO(nullptr), mBlurredAO(nullptr), mNoiseTexture(nullptr)
    , mRadius(1.5f), mBias(0.02f), mIntensity(1.0f)
{
    mSsaoPass = new FullscreenPass("pp_fullscreen.vert", "pp_ssao.frag");
    mSsaoPass->getPass()->addTextureUnit(0, nullptr, "uDepthTex");
    mSsaoPass->getPass()->addTextureUnit(1, nullptr, "uNoiseTex");

    mBlurPass = new FullscreenPass("pp_fullscreen.vert", "pp_ssao_blur.frag");
    mBlurPass->getPass()->addTextureUnit(0, nullptr, "uInputTex");

    mCompositePass = new FullscreenPass("pp_fullscreen.vert", "pp_ssao_composite.frag");
    mCompositePass->getPass()->addTextureUnit(0, nullptr, "uSceneTex");
    mCompositePass->getPass()->addTextureUnit(1, nullptr, "uAOTex");

    // Hemisphere kernel (view space, +Z up) - more samples closer to the
    // origin, mirrors the well-known LearnOpenGL SSAO sample distribution.
    mKernel.reserve(SSAO_KERNEL_SIZE);
    for (int i = 0; i < SSAO_KERNEL_SIZE; ++i)
    {
        Vec3 s(
            (std::rand() / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f,
            (std::rand() / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f,
            (std::rand() / static_cast<float>(RAND_MAX)));
        s = s.normalized();
        s = s * (std::rand() / static_cast<float>(RAND_MAX));
        float scale = static_cast<float>(i) / static_cast<float>(SSAO_KERNEL_SIZE);
        scale = 0.1f + scale * scale * 0.9f;
        mKernel.push_back(s * scale);
    }

    // 4x4 tiled rotation noise (tangent-space, z=0) so the tangent basis
    // varies per-pixel and hides the kernel's banding when tiled.
    unsigned char noiseData[4 * 4 * 3];
    for (int i = 0; i < 16; ++i)
    {
        float nx = (std::rand() / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f;
        float ny = (std::rand() / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f;
        noiseData[i * 3 + 0] = static_cast<unsigned char>((nx * 0.5f + 0.5f) * 255.0f);
        noiseData[i * 3 + 1] = static_cast<unsigned char>((ny * 0.5f + 0.5f) * 255.0f);
        noiseData[i * 3 + 2] = 0;
    }
    mNoiseTexture = new Texture("ssao_noise", TEX_TYPE_2D);
    mNoiseTexture->setFilter(TFO_POINT);
    mNoiseTexture->setAddressMode(TAM_WRAP);
    mNoiseTexture->loadFromMemory(4, 4, PF_R8G8B8, noiseData);
}

SSAOEffect::~SSAOEffect()
{
    releaseTargets();
    if (mNoiseTexture) { mNoiseTexture->release(); delete mNoiseTexture; }
    delete mSsaoPass;
    delete mBlurPass;
    delete mCompositePass;
}

void SSAOEffect::releaseTargets()
{
    if (mRawAO) { mRawAO->release(); delete mRawAO; mRawAO = nullptr; }
    if (mBlurredAO) { mBlurredAO->release(); delete mBlurredAO; mBlurredAO = nullptr; }
}

void SSAOEffect::resize(int width, int height)
{
    releaseTargets();
    mRawAO = new RenderTexture("ssao_raw", width, height, PF_R16F, false);
    mRawAO->create();
    mBlurredAO = new RenderTexture("ssao_blurred", width, height, PF_R16F, false);
    mBlurredAO->create();
}

void SSAOEffect::apply(RenderSystem& rs, Texture* sceneColour, Texture* sceneDepth, RenderTexture* output)
{
    if (!mRawAO || !mBlurredAO || !sceneDepth) return;

    Mat4 proj = rs.getProjection();
    Mat4 invProj = proj.inverted();

    Pass* ssaoPass = mSsaoPass->getPass();
    rs.setRenderTarget(mRawAO);
    ssaoPass->setTextureUnitTexture(0, sceneDepth);
    ssaoPass->setTextureUnitTexture(1, mNoiseTexture);
    ssaoPass->getFragmentProgramParameters()->setNamedConstant("uInvProj", invProj.x, 16);
    ssaoPass->getFragmentProgramParameters()->setNamedConstant("uProj", proj.x, 16);
    ssaoPass->getFragmentProgramParameters()->setNamedConstant("uTexelSize",
        1.0f / static_cast<float>(sceneDepth->getWidth()), 1.0f / static_cast<float>(sceneDepth->getHeight()), 0.0f);
    ssaoPass->getFragmentProgramParameters()->setNamedConstant("uNoiseScale",
        static_cast<float>(mRawAO->getWidth()) / 4.0f, static_cast<float>(mRawAO->getHeight()) / 4.0f, 0.0f);
    ssaoPass->getFragmentProgramParameters()->setNamedConstant("uRadius", mRadius);
    ssaoPass->getFragmentProgramParameters()->setNamedConstant("uBias", mBias);
    for (int i = 0; i < SSAO_KERNEL_SIZE; ++i)
    {
        char uniformName[24];
        snprintf(uniformName, sizeof(uniformName), "uKernel[%d]", i);
        ssaoPass->getFragmentProgramParameters()->setNamedConstant(uniformName, mKernel[i].x, mKernel[i].y, mKernel[i].z);
    }
    rs.renderFullscreenPass(ssaoPass);

    Pass* blurPass = mBlurPass->getPass();
    rs.setRenderTarget(mBlurredAO);
    blurPass->setTextureUnitTexture(0, mRawAO->getColourTexture());
    blurPass->getFragmentProgramParameters()->setNamedConstant("uTexelSize",
        1.0f / static_cast<float>(mRawAO->getWidth()), 1.0f / static_cast<float>(mRawAO->getHeight()), 0.0f);
    rs.renderFullscreenPass(blurPass);

    Pass* compositePass = mCompositePass->getPass();
    rs.setRenderTarget(output);
    compositePass->setTextureUnitTexture(0, sceneColour);
    compositePass->setTextureUnitTexture(1, mBlurredAO->getColourTexture());
    compositePass->getFragmentProgramParameters()->setNamedConstant("uIntensity", mIntensity);
    rs.renderFullscreenPass(compositePass);
}

// ===========================================================================
// FXAAEffect
// ===========================================================================

FXAAEffect::FXAAEffect()
    : PostProcessEffect("FXAA"), mPass(nullptr), mWidth(1), mHeight(1)
{
    mPass = new FullscreenPass("pp_fullscreen.vert", "pp_fxaa.frag");
    mPass->getPass()->addTextureUnit(0, nullptr, "uInputTex");
}

FXAAEffect::~FXAAEffect()
{
    delete mPass;
}

void FXAAEffect::resize(int width, int height)
{
    mWidth = width > 0 ? width : 1;
    mHeight = height > 0 ? height : 1;
}

void FXAAEffect::apply(RenderSystem& rs, Texture* sceneColour, Texture*, RenderTexture* output)
{
    rs.setRenderTarget(output);
    mPass->getPass()->setTextureUnitTexture(0, sceneColour);
    mPass->getPass()->getFragmentProgramParameters()->setNamedConstant("uTexelSize",
        1.0f / static_cast<float>(mWidth), 1.0f / static_cast<float>(mHeight), 0.0f);
    rs.renderFullscreenPass(mPass->getPass());
}

// ===========================================================================
// PostProcessChain
// ===========================================================================

PostProcessChain::PostProcessChain()
    : mWidth(0), mHeight(0), mPing(nullptr), mPong(nullptr), mPresentPass(nullptr)
{
    mPresentPass = new FullscreenPass("pp_fullscreen.vert", "pp_copy.frag");
    mPresentPass->getPass()->addTextureUnit(0, nullptr, "uInputTex");
}

PostProcessChain::~PostProcessChain()
{
    releaseTargets();
    delete mPresentPass;
    for (PostProcessEffect* fx : mEffects) delete fx;
}

void PostProcessChain::releaseTargets()
{
    if (mPing) { mPing->release(); delete mPing; mPing = nullptr; }
    if (mPong) { mPong->release(); delete mPong; mPong = nullptr; }
}

bool PostProcessChain::resize(int width, int height)
{
    if (width <= 0 || height <= 0) return false;
    if (width == mWidth && height == mHeight && mPing && mPong) return true;

    RenderTexture* newPing = new RenderTexture("pp_chain_ping", width, height, PF_RGBA16F, false);
    if (!newPing->create())
    {
        newPing->release();
        delete newPing;
        return false;
    }
    RenderTexture* newPong = new RenderTexture("pp_chain_pong", width, height, PF_RGBA16F, false);
    if (!newPong->create())
    {
        newPong->release();
        delete newPong;
        newPing->release();
        delete newPing;
        return false;
    }

    releaseTargets();
    mPing = newPing;
    mPong = newPong;
    mWidth = width;
    mHeight = height;

    for (PostProcessEffect* fx : mEffects)
        fx->resize(width, height);
    return true;
}

void PostProcessChain::addEffect(PostProcessEffect* effect)
{
    if (!effect) return;
    mEffects.push_back(effect);
    if (mWidth > 0 && mHeight > 0)
        effect->resize(mWidth, mHeight);
}

PostProcessEffect* PostProcessChain::getEffect(const std::string& name) const
{
    for (PostProcessEffect* fx : mEffects)
        if (fx->getName() == name) return fx;
    return nullptr;
}

void PostProcessChain::render(RenderSystem& rs, Texture* sceneColour, Texture* sceneDepth, int targetWidth, int targetHeight)
{
    Texture* current = sceneColour;
    bool useA = true;

    for (PostProcessEffect* fx : mEffects)
    {
        if (!fx->isEnabled()) continue;
        RenderTexture* dst = useA ? mPing : mPong;
        if (!dst) continue;
        fx->apply(rs, current, sceneDepth, dst);
        current = dst->getColourTexture();
        useA = !useA;
    }

    rs.setRenderTarget(nullptr);
    rs.setViewport(0, 0, targetWidth, targetHeight);
    mPresentPass->getPass()->setTextureUnitTexture(0, current);
    rs.renderFullscreenPass(mPresentPass->getPass());
}

} // namespace Aurora
