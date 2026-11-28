/** ****************************************************************************
  Aurora RenderSystem implementation.
**************************************************************************** */
#include "Aurora/RenderSystem.h"
#include "Aurora/Mesh.h"
#include "Aurora/VertexData.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Texture.h"
#include "Aurora/GLStateCacheManager.h"
#include "Aurora/DepthBuffer.h"
#include "Aurora/HardwareOcclusionQuery.h"
#include "Aurora/RenderTarget.h"
#include "Aurora/Viewport.h"
#include "Aurora/Light.h"
#include "Aurora/RenderPipeline.h"
#include "Aurora/Shadow/CascadedShadowMap.h"
#include "Aurora/ImageBasedLighting.h"
#include "Aurora/Log.h"
#include <algorithm>

namespace Aurora
{

// glFrontFace is never changed (stays the GL default, CCW), so culling mode
// maps directly to a glCullFace face argument, matching Ogre's GL renderer:
// CULL_CLOCKWISE culls back faces, CULL_ANTICLOCKWISE culls front faces.
static GLenum cullModeToGL(CullMode mode)
{
    switch (mode)
    {
        case CULL_NONE: return GL_BACK; // unused: caller disables GL_CULL_FACE instead
        case CULL_CLOCKWISE: return GL_BACK;
        case CULL_ANTICLOCKWISE: return GL_FRONT;
    }
    return GL_BACK;
}

static GLenum sceneBlendFactorToGL(SceneBlendFactor f)
{
    switch (f)
    {
        case SBF_ONE: return GL_ONE;
        case SBF_ZERO: return GL_ZERO;
        case SBF_DEST_COLOUR: return GL_DST_COLOR;
        case SBF_SOURCE_COLOUR: return GL_SRC_COLOR;
        case SBF_ONE_MINUS_DEST_COLOUR: return GL_ONE_MINUS_DST_COLOR;
        case SBF_ONE_MINUS_SOURCE_COLOUR: return GL_ONE_MINUS_SRC_COLOR;
        case SBF_DEST_ALPHA: return GL_DST_ALPHA;
        case SBF_ONE_MINUS_DEST_ALPHA: return GL_ONE_MINUS_DST_ALPHA;
        case SBF_SOURCE_ALPHA: return GL_SRC_ALPHA;
        case SBF_ONE_MINUS_SOURCE_ALPHA: return GL_ONE_MINUS_SRC_ALPHA;
    }
    return GL_ONE;
}

static GLenum compareFunctionToGL(CompareFunction f)
{
    switch (f)
    {
        case CMPF_ALWAYS_FAIL: return GL_NEVER;
        case CMPF_ALWAYS_PASS: return GL_ALWAYS;
        case CMPF_LESS: return GL_LESS;
        case CMPF_LESS_EQUAL: return GL_LEQUAL;
        case CMPF_EQUAL: return GL_EQUAL;
        case CMPF_NOT_EQUAL: return GL_NOTEQUAL;
        case CMPF_GREATER_EQUAL: return GL_GEQUAL;
        case CMPF_GREATER: return GL_GREATER;
    }
    return GL_LESS;
}

static GLenum stencilOpToGL(StencilOperation op)
{
    switch (op)
    {
        case SOP_KEEP: return GL_KEEP;
        case SOP_ZERO: return GL_ZERO;
        case SOP_REPLACE: return GL_REPLACE;
        case SOP_INCREMENT: return GL_INCR;
        case SOP_DECREMENT: return GL_DECR;
        case SOP_INCREMENT_WRAP: return GL_INCR_WRAP;
        case SOP_DECREMENT_WRAP: return GL_DECR_WRAP;
        case SOP_INVERT: return GL_INVERT;
    }
    return GL_KEEP;
}

static GLenum stencilFaceToGL(StencilFace face)
{
    switch (face)
    {
        case SF_FRONT: return GL_FRONT;
        case SF_BACK: return GL_BACK;
        case SF_FRONT_AND_BACK: return GL_FRONT_AND_BACK;
    }
    return GL_FRONT_AND_BACK;
}

RenderSystem::RenderSystem()
    : mWidth(0), mHeight(0), mStateCache(nullptr), mVAO(0), mBoundProgram(nullptr),
      mPipeline(new ForwardPipeline())
{
    mProjection = Mat4();
    mView = Mat4();
    mModel = Mat4();
}

RenderSystem::~RenderSystem()
{
    shutdown();
    delete mPipeline;
}

static void GLAPIENTRY glDebugCallback(GLenum source, GLenum type, GLuint id, GLenum severity,
                                       GLsizei length, const GLchar* message, const void* userParam)
{
    (void)source; (void)id; (void)length; (void)userParam;
    if (type == GL_DEBUG_TYPE_ERROR || severity == GL_DEBUG_SEVERITY_HIGH)
        Log::error("GL debug: %s", message);
    else
        Log::warning("GL debug: %s", message);
}

bool RenderSystem::initialize(int width, int height, bool enableGLDebug)
{
    // Init the state cache first so the VAO bind below is tracked by it.
    mStateCache = &GLStateCacheManager::getSingleton();
    mStateCache->initializeCache();

    // Core profile has no default vertex array object; without one bound,
    // glVertexAttribPointer/glDrawArrays are no-ops and nothing renders.
    glGenVertexArrays(1, &mVAO);
    mStateCache->bindGLVertexArray(mVAO);

    if (enableGLDebug && (GLAD_GL_KHR_debug || GLAD_GL_ARB_debug_output))
    {
        glEnable(GL_DEBUG_OUTPUT);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        glDebugMessageCallback(glDebugCallback, nullptr);
    }

    mStateCache->setDepthTest(true);
    mStateCache->setDepthMask(true);
    mStateCache->setCullFace(true);
    mStateCache->setCullFaceMode(GL_BACK);

    mWidth = width;
    mHeight = height;
    return true;
}

void RenderSystem::shutdown()
{
    for (DepthBuffer* db : mDepthBuffers) { db->release(); delete db; }
    mDepthBuffers.clear();
    for (HardwareOcclusionQuery* q : mOcclusionQueries) delete q;
    mOcclusionQueries.clear();

    if (mVAO)
    {
        glDeleteVertexArrays(1, &mVAO);
        mVAO = 0;
    }
}

void RenderSystem::setClearColor(float r, float g, float b, float a)
{
    glClearColor(r, g, b, a);
}

void RenderSystem::setClearDepth(float depth)
{
    if (mClearDepth != depth)
    {
        mClearDepth = depth;
        glClearDepth(depth);
    }
}

void RenderSystem::setClearStencil(int stencil)
{
    if (mClearStencil != stencil)
    {
        mClearStencil = stencil;
        glClearStencil(stencil);
    }
}

void RenderSystem::resetFrameStats()
{
    mDrawCalls = 0;
    mStateCache->resetSwitchCounters();
}

RenderSystem::FrameStats RenderSystem::getFrameStats() const
{
    FrameStats stats;
    stats.drawCalls = mDrawCalls;
    stats.programSwitches = mStateCache->getProgramSwitches();
    stats.textureSwitches = mStateCache->getTextureSwitches();
    return stats;
}

void RenderSystem::clear(bool colour, bool depth, bool stencil)
{
    GLbitfield mask = 0;
    if (colour) mask |= GL_COLOR_BUFFER_BIT;
    if (depth) mask |= GL_DEPTH_BUFFER_BIT;
    if (stencil) mask |= GL_STENCIL_BUFFER_BIT;
    if (!mask) return;

    // glClear(GL_DEPTH_BUFFER_BIT) is a no-op while glDepthMask is false -
    // and it's left false after any full-screen pass (post-process, blit).
    // Force it on for the clear so this always actually clears, regardless
    // of whatever the previous draw last set the mask to.
    if (depth) mStateCache->setDepthMask(true);
    glClear(mask);
}

void RenderSystem::setViewport(int x, int y, int w, int h)
{
    mViewportX = x; mViewportY = y; mViewportW = w; mViewportH = h;
    mStateCache->setGLViewport(x, y, w, h);
}

void RenderSystem::setViewport(Viewport* viewport)
{
    if (!viewport) return;

    int x, y, w, h;
    viewport->getActualDimensions(x, y, w, h);
    mStateCache->setGLViewport(x, y, w, h);

    if (viewport->coversWholeTarget())
    {
        mStateCache->setScissorTest(false);
    }
    else
    {
        mStateCache->setGLScissor(x, y, w, h);
        mStateCache->setScissorTest(true);
    }
}

void RenderSystem::setProjection(const Mat4& proj)
{
    mProjection = proj;
    ++mCameraUniformVersion;
}

void RenderSystem::setView(const Mat4& view)
{
    mView = view;
    mCameraWorldPosition = mView.inverted().getTrans();
    ++mCameraUniformVersion;
}

void RenderSystem::setModel(const Mat4& model)
{
    mModel = model;
}

void RenderSystem::uploadCameraUniforms()
{
    // Upload uProj/uView only when the bound program or the camera matrices
    // changed since the last upload — avoids redundant glUniformMatrix4fv
    // on every draw call (the matrices are per-camera, not per-object).
    GLuint prog = mBoundProgram ? mBoundProgram->getProgramHandle() : 0;
    if (prog == mCameraUniformProgram && mCameraUniformVersion == mCameraUniformUploadedVersion)
        return;

    GLint projLoc = mBoundProgram->getUniformLocation("uProj");
    GLint viewLoc = mBoundProgram->getUniformLocation("uView");
    if (projLoc >= 0) mBoundProgram->setUniformMat4(projLoc, mProjection);
    if (viewLoc >= 0) mBoundProgram->setUniformMat4(viewLoc, mView);

    // Shadow-map uniforms piggyback on the same per-(program,camera-version)
    // gate as uProj/uView above - the shadow data itself only changes once a
    // frame (Scene::updateShadowMaps() runs before the main camera's
    // setProjection/setView call that bumps mCameraUniformVersion), so this
    // is exactly the right cadence and needs no separate version counter.
    // A shader that doesn't declare any uCsm* uniform pays only the failed
    // getUniformLocation() lookups, same as it already does for uModel.
    // Fixed unit past the low indices materials use for their own
    // diffuse/normal/etc. texture units, so the two never collide.
    const unsigned int kShadowMapTextureUnit = 6;

    // Local light shadow maps. Units are claimed unconditionally for the same
    // reason as the IBL/CSM samplers: a samplerCube left at unit 0 collides
    // with the sampler2D there and GL rejects the draw outright.
    {
        const unsigned int kPointShadowUnit0 = 11;
        const unsigned int kPointShadowUnit1 = 12;
        const unsigned int kSpotShadowUnit0 = 13;
        const unsigned int kSpotShadowUnit1 = 14;
        GLint loc;
        loc = mBoundProgram->getUniformLocation("uPointShadow0");
        if (loc >= 0) mBoundProgram->setUniform1i(loc, kPointShadowUnit0);
        loc = mBoundProgram->getUniformLocation("uPointShadow1");
        if (loc >= 0) mBoundProgram->setUniform1i(loc, kPointShadowUnit1);
        loc = mBoundProgram->getUniformLocation("uSpotShadow0");
        if (loc >= 0) mBoundProgram->setUniform1i(loc, kSpotShadowUnit0);
        loc = mBoundProgram->getUniformLocation("uSpotShadow1");
        if (loc >= 0) mBoundProgram->setUniform1i(loc, kSpotShadowUnit1);
        loc = mBoundProgram->getUniformLocation("uLocalShadowBias");
        if (loc >= 0) mBoundProgram->setUniform1f(loc, mLocalShadowBias);

        for (int i = 0; i < 2; ++i)
        {
            if (mPointShadowMaps[i]) mPointShadowMaps[i]->bind(kPointShadowUnit0 + i);
            if (mSpotShadowMaps[i]) mSpotShadowMaps[i]->bind(kSpotShadowUnit0 + i);
            GLint matLoc = mBoundProgram->getUniformLocation("uSpotShadowMat[" + std::to_string(i) + "]");
            if (matLoc >= 0) mBoundProgram->setUniformMat4(matLoc, mSpotShadowMat[i].x);
        }
    }

    // Claim the unit even with no shadow map bound. uCsmShadowMap is a
    // sampler2DArray; left at its default unit 0 it collides with the
    // sampler2D that normally lives there, and GL rejects two sampler TYPES
    // on one unit with GL_INVALID_OPERATION at draw time. Any material whose
    // shader merely includes shadow_csm.glsl would fail to draw with shadows
    // off - which is precisely the case the include is designed to support.
    {
        GLint texLoc = mBoundProgram->getUniformLocation("uCsmShadowMap");
        if (texLoc >= 0) mBoundProgram->setUniform1i(texLoc, static_cast<int>(kShadowMapTextureUnit));

        // And write the cascade count EVERY draw, zero when there's no map.
        // A uniform keeps its value inside the program object until something
        // overwrites it, so leaving this unset doesn't mean "0" - it means
        // "whatever the last frame that had shadows put there". Turning
        // shadows off would then appear to do nothing, because the shader
        // kept sampling a stale cascade count.
        GLint numLoc = mBoundProgram->getUniformLocation("uCsmNumCascades");
        if (numLoc >= 0)
            mBoundProgram->setUniform1i(numLoc, (mShadowMap && mShadowMap->getShadowMapArray())
                                                    ? mShadowMap->getNumCascades() : 0);

        // Também todos os draws, e pela mesma razão que o de cima: desligar o
        // debug tem de apagar o valor anterior, não deixá-lo pendurado.
        GLint dbgLoc = mBoundProgram->getUniformLocation("uDebugShowCascades");
        if (dbgLoc >= 0) mBoundProgram->setUniform1f(dbgLoc, mDebugShowCascades ? 1.0f : 0.0f);
    }

    if (mShadowMap && mShadowMap->getShadowMapArray())
    {
        mShadowMap->getShadowMapArray()->bind(kShadowMapTextureUnit);
        // (uCsmNumCascades is written unconditionally above, so it can reach 0.)

        GLint blendLoc = mBoundProgram->getUniformLocation("uCsmBlendBand");
        if (blendLoc >= 0) mBoundProgram->setUniform1f(blendLoc, mShadowMap->getBlendBandFraction());

        GLint sizeLoc = mBoundProgram->getUniformLocation("uCsmInvShadowMapSize");
        if (sizeLoc >= 0 && mShadowMap->getResolution() > 0)
            mBoundProgram->setUniform1f(sizeLoc, 1.0f / static_cast<float>(mShadowMap->getResolution()));

        for (int i = 0; i < mShadowMap->getNumCascades(); ++i)
        {
            std::string idx = "[" + std::to_string(i) + "]";

            GLint vpLoc = mBoundProgram->getUniformLocation("uCsmViewProj" + idx);
            if (vpLoc >= 0) mBoundProgram->setUniformMat4(vpLoc, mShadowMap->getCascadeViewProj(i));

            GLint cBiasLoc = mBoundProgram->getUniformLocation("uCsmConstantBias" + idx);
            if (cBiasLoc >= 0) mBoundProgram->setUniform1f(cBiasLoc, mShadowMap->getCascadeConstantBias(i));

            GLint nBiasLoc = mBoundProgram->getUniformLocation("uCsmNormalOffsetBias" + idx);
            if (nBiasLoc >= 0) mBoundProgram->setUniform1f(nBiasLoc, mShadowMap->getCascadeNormalOffsetBias(i));

            GLint splitLoc = mBoundProgram->getUniformLocation("uCsmSplitDepths" + idx);
            if (splitLoc >= 0) mBoundProgram->setUniform1f(splitLoc, mShadowMap->getSplitDepth(i));
        }
        // One extra split-depth entry (splits has numCascades+1 boundaries).
        GLint lastSplitLoc = mBoundProgram->getUniformLocation(
            "uCsmSplitDepths[" + std::to_string(mShadowMap->getNumCascades()) + "]");
        if (lastSplitLoc >= 0) mBoundProgram->setUniform1f(lastSplitLoc, mShadowMap->getSplitDepth(mShadowMap->getNumCascades()));
    }

    mCameraUniformProgram = prog;
    mCameraUniformUploadedVersion = mCameraUniformVersion;
}

void RenderSystem::setRenderTarget(RenderTarget* target)
{
    mCurrentTarget = target;
    if (target)
    {
        target->bind();
    }
    else
    {
        // Must go through the cache (not a raw glBindFramebuffer) - otherwise
        // the cache keeps believing whatever FBO was bound last, and the next
        // setRenderTarget(sameTarget) call sees "no change" and skips the
        // real glBindFramebuffer, silently leaving rendering on this target.
        mStateCache->bindGLFrameBuffer(GL_FRAMEBUFFER, 0);
        mStateCache->setGLViewport(0, 0, mWidth, mHeight);
    }
}

void RenderSystem::applyPass(Pass* pass)
{
    if (!pass) return;

    if (!pass->getLinkedProgram() && !pass->hasFailedToLink())
        pass->createGpuProgram();

    mBoundProgram = pass->getLinkedProgram();
    if (!mBoundProgram) return;

    mBoundProgram->bind();
    mStateCache->useGLProgram(mBoundProgram->getProgramHandle());
    mStateCache->setDepthMask(pass->getDepthWrite());
    mStateCache->setDepthTest(pass->getDepthCheck());
    mStateCache->setDepthFunc(compareFunctionToGL(pass->getDepthFunc()));
    mStateCache->setPolygonOffset(pass->getDepthBiasEnabled(), pass->getDepthBiasFactor(), pass->getDepthBiasUnits());
    mStateCache->setCullFace(pass->getCullingMode() != CULL_NONE);
    mStateCache->setCullFaceMode(cullModeToGL(pass->getCullingMode()));

    if (pass->getBlendEnabled())
    {
        mStateCache->setBlend(true);
        mStateCache->setBlendFunc(sceneBlendFactorToGL(pass->getBlendSrc()), sceneBlendFactorToGL(pass->getBlendDst()));
    }
    else
    {
        mStateCache->setBlend(false);
    }

    // Bind textures and set sampler uniforms
    bool haveColorTex = false;
    bool haveLightmapTex = false;
    bool haveCausticTex = false;
    bool haveDetailTex = false;
    bool haveNormalTex = false;
    bool haveSpecularTex = false;
    bool haveMetallicRoughnessTex = false;
    bool haveAOTex = false;
    bool haveEmissiveTex = false;
    float colorTexScaleX = 1.0f, colorTexScaleY = 1.0f;
    for (const auto& tu : pass->getTextureUnits())
    {
        Texture* tex = tu.activeTexture();
        if (tex)
        {
            mStateCache->bindGLTexture(tex->getType(), tu.unit, tex->getHandle());
            mBoundProgram->setUniform1i(mBoundProgram->getUniformLocation(tu.samplerName), tu.unit);
            if (tu.samplerName == "uColorTex")
            {
                haveColorTex = true;
                colorTexScaleX = tu.scaleX;
                colorTexScaleY = tu.scaleY;
            }
            else if (tu.samplerName == "uLightmapTex") haveLightmapTex = true;
            else if (tu.samplerName == "uCausticTex") haveCausticTex = true;
            else if (tu.samplerName == "uDetailTex") haveDetailTex = true;
            else if (tu.samplerName == "uNormalTex") haveNormalTex = true;
            else if (tu.samplerName == "uSpecularTex") haveSpecularTex = true;
            else if (tu.samplerName == "uMetallicRoughnessTex") haveMetallicRoughnessTex = true;
            else if (tu.samplerName == "uAOTex") haveAOTex = true;
            else if (tu.samplerName == "uEmissiveTex") haveEmissiveTex = true;
        }
    }

    // Material surface data (Ogre pass ambient/diffuse/emissive) + texture
    // tiling - fixed-name contract, same as uModel/uView/uProj: a material
    // never registers these, RenderSystem just uploads them if the bound
    // shader happens to declare them.
    // NOTE: uAmbient is deliberately NOT uploaded from the Pass. Ambient
    // light belongs to the scene (Scene::getAmbientColour -> setAmbientColour
    // below), not to each material - one surface can't have its own ambient
    // sky. A Pass::getAmbient() write used to sit here and was silently
    // overwritten by the scene value a few dozen lines down every single
    // draw, which made the material's "ambient" field look like it worked
    // sometimes. Materials keep parsing the field (see material.plan) but it
    // does not feed uAmbient.
    GLint diffuseLoc = mBoundProgram->getUniformLocation("uDiffuse");
    if (diffuseLoc >= 0)
    {
        const Vec3& d = pass->getDiffuse();
        mBoundProgram->setUniform3f(diffuseLoc, d.x, d.y, d.z);
    }
    GLint emissiveLoc = mBoundProgram->getUniformLocation("uEmissive");
    if (emissiveLoc >= 0)
    {
        const Vec3& e = pass->getEmissive();
        mBoundProgram->setUniform3f(emissiveLoc, e.x, e.y, e.z);
    }
    GLint metallicLoc = mBoundProgram->getUniformLocation("uMetallic");
    if (metallicLoc >= 0) mBoundProgram->setUniform1f(metallicLoc, pass->getMetallic());
    GLint roughnessLoc = mBoundProgram->getUniformLocation("uRoughness");
    if (roughnessLoc >= 0) mBoundProgram->setUniform1f(roughnessLoc, pass->getRoughness());
    GLint aoLoc = mBoundProgram->getUniformLocation("uAO");
    if (aoLoc >= 0) mBoundProgram->setUniform1f(aoLoc, pass->getAmbientOcclusion());
    GLint alphaTestLoc = mBoundProgram->getUniformLocation("uAlphaTest");
    if (alphaTestLoc >= 0) mBoundProgram->setUniform1f(alphaTestLoc, pass->getAlphaTest());

    GLint texScaleLoc = mBoundProgram->getUniformLocation("uTexScale");
    if (texScaleLoc >= 0) mBoundProgram->setUniform2f(texScaleLoc, colorTexScaleX, colorTexScaleY);

    GLint unlitLoc = mBoundProgram->getUniformLocation("uUnlit");
    if (unlitLoc >= 0) mBoundProgram->setUniform1i(unlitLoc, mUnlit ? 1 : 0);

    GLint clipPlaneLoc = mBoundProgram->getUniformLocation("uClipPlane");
    if (clipPlaneLoc >= 0)
        mBoundProgram->setUniform4f(clipPlaneLoc, mClipPlane.x, mClipPlane.y, mClipPlane.z, mClipPlane.w);

    // Material texture-presence flags are inferred from sampler bindings.
    // This keeps Forward and G-buffer techniques on the same contract and
    // avoids stale per-material booleans when tools swap maps at runtime.
    GLint useColorLoc = mBoundProgram->getUniformLocation("uUseColorTex");
    if (useColorLoc >= 0) mBoundProgram->setUniform1i(useColorLoc, haveColorTex ? 1 : 0);
    GLint useDetailLoc = mBoundProgram->getUniformLocation("uUseDetailTex");
    if (useDetailLoc >= 0) mBoundProgram->setUniform1i(useDetailLoc, haveDetailTex ? 1 : 0);
    GLint useCausticLoc = mBoundProgram->getUniformLocation("uUseCausticTex");
    if (useCausticLoc >= 0) mBoundProgram->setUniform1i(useCausticLoc, haveCausticTex ? 1 : 0);
    GLint useLightmapLoc = mBoundProgram->getUniformLocation("uUseLightmapTex");
    if (useLightmapLoc >= 0) mBoundProgram->setUniform1i(useLightmapLoc, haveLightmapTex ? 1 : 0);
    GLint useNormalLoc = mBoundProgram->getUniformLocation("uUseNormalTex");
    if (useNormalLoc >= 0) mBoundProgram->setUniform1i(useNormalLoc, haveNormalTex ? 1 : 0);
    GLint useSpecLoc = mBoundProgram->getUniformLocation("uUseSpecularTex");
    if (useSpecLoc >= 0) mBoundProgram->setUniform1i(useSpecLoc, haveSpecularTex ? 1 : 0);
    GLint useMRLoc = mBoundProgram->getUniformLocation("uUseMetallicRoughnessTex");
    if (useMRLoc >= 0) mBoundProgram->setUniform1i(useMRLoc, haveMetallicRoughnessTex ? 1 : 0);
    GLint useAOLoc = mBoundProgram->getUniformLocation("uUseAOTex");
    if (useAOLoc >= 0) mBoundProgram->setUniform1i(useAOLoc, haveAOTex ? 1 : 0);
    GLint useEmissiveLoc = mBoundProgram->getUniformLocation("uUseEmissiveTex");
    if (useEmissiveLoc >= 0) mBoundProgram->setUniform1i(useEmissiveLoc, haveEmissiveTex ? 1 : 0);

    GLint useIBLLoc = mBoundProgram->getUniformLocation("uUseIBL");
    bool haveIBL = mIBL && mIBL->isReady();
    if (useIBLLoc >= 0) mBoundProgram->setUniform1i(useIBLLoc, haveIBL ? 1 : 0);
    // The sampler UNITS are assigned unconditionally, even with IBL off. A
    // sampler left at its default unit 0 collides with the sampler2D that
    // normally lives there, and GL rejects two different sampler TYPES on one
    // unit with GL_INVALID_OPERATION at draw time - so a shader merely
    // *declaring* unused cube samplers (any material including
    // ibl_lighting.glsl) would fail to draw. Sampling an unbound unit is
    // well-defined and simply reads black, which is what uUseIBL=false wants
    // anyway.
    {
        const unsigned int irradianceUnit = 7;
        const unsigned int prefilteredUnit = 8;
        const unsigned int brdfUnit = 9;
        const unsigned int environmentUnit = 10;
        GLint loc;
        loc = mBoundProgram->getUniformLocation("uIrradianceMap");
        if (loc >= 0) mBoundProgram->setUniform1i(loc, irradianceUnit);
        loc = mBoundProgram->getUniformLocation("uPrefilteredMap");
        if (loc >= 0) mBoundProgram->setUniform1i(loc, prefilteredUnit);
        loc = mBoundProgram->getUniformLocation("uBRDFLUT");
        if (loc >= 0) mBoundProgram->setUniform1i(loc, brdfUnit);
        loc = mBoundProgram->getUniformLocation("uEnvironmentMap");
        if (loc >= 0) mBoundProgram->setUniform1i(loc, environmentUnit);

        if (haveIBL)
        {
            mIBL->getIrradianceMap()->bind(irradianceUnit);
            mIBL->getPrefilteredMap()->bind(prefilteredUnit);
            mIBL->getBRDFLUT()->bind(brdfUnit);
            mIBL->getEnvironmentMap()->bind(environmentUnit);
            mBoundProgram->setUniform1f(mBoundProgram->getUniformLocation("uMaxReflectionLod"), mIBL->getMaxReflectionLod());
            mBoundProgram->setUniform1f(mBoundProgram->getUniformLocation("uIBLIntensity"), mIBLIntensity);
        }
    }

    // Apply material-level parameters (uLightDir, uTime, etc.)
    mBoundProgram->bindParameters(*pass->getVertexProgramParameters());
    mBoundProgram->bindParameters(*pass->getFragmentProgramParameters());

    // Fill and apply auto-constants (world/view/proj, camera, time, ...).
    AutoParamSource src;
    src.world = mModel;
    src.view = mView;
    src.projection = mProjection;
    src.textureViewProj = mTextureViewProj;
    src.cameraPosition = mCameraWorldPosition;
    src.time = mTime;

    size_t lightCount = 0;
    for (Light* l : mLights)
    {
        if (lightCount >= AURORA_MAX_LIGHTS) break;
        if (!l || !l->isVisible()) continue;
        LightAutoParams& lp = src.lights[lightCount];
        lp.position = (l->getType() == LT_DIRECTIONAL) ? -l->getDirection() : l->getPosition();
        lp.direction = l->getDirection();
        lp.diffuse = l->getDiffuseColour();
        lp.range = l->getRange();
        lp.attenConstant = l->getAttenuationConstant();
        lp.attenLinear = l->getAttenuationLinear();
        lp.attenQuadratic = l->getAttenuationQuadratic();
        ++lightCount;

        // Direct array upload for assets/shaders/forward_lighting.glsl's
        // Aurora_EvaluateLights/Aurora_EvaluateSingleLight - bypasses the
        // AutoConstantEntry/setNamedAutoConstant system above (which would
        // need every material to register 8 uniforms per light attribute
        // individually) in favour of the same pattern already used for the
        // uCsm* shadow uniforms and uLightDir/uSunColour/uAmbient: direct
        // getUniformLocation() + conditional upload, cheap (cached lookup,
        // no-op for programs that don't declare the array) and needs zero
        // per-material configuration. mLights here is "this draw call's
        // lights" (see RenderPipeline's per-item clearLights()/addLight()),
        // not necessarily every light in the scene - see forward_lighting.glsl.
        std::string idx = "[" + std::to_string(lightCount - 1) + "]";
        GLint posLoc = mBoundProgram->getUniformLocation("uLightPosition" + idx);
        if (posLoc >= 0) mBoundProgram->setUniform3f(posLoc, lp.position.x, lp.position.y, lp.position.z);
        GLint dirLoc2 = mBoundProgram->getUniformLocation("uLightDirection" + idx);
        if (dirLoc2 >= 0) mBoundProgram->setUniform3f(dirLoc2, lp.direction.x, lp.direction.y, lp.direction.z);
        GLint diffLoc = mBoundProgram->getUniformLocation("uLightDiffuse" + idx);
        if (diffLoc >= 0) mBoundProgram->setUniform3f(diffLoc, lp.diffuse.x, lp.diffuse.y, lp.diffuse.z);
        GLint specLoc = mBoundProgram->getUniformLocation("uLightSpecular" + idx);
        if (specLoc >= 0)
        {
            const Vec3& s = l->getSpecularColour();
            mBoundProgram->setUniform3f(specLoc, s.x, s.y, s.z);
        }
        GLint attenLoc = mBoundProgram->getUniformLocation("uLightAttenuation" + idx);
        if (attenLoc >= 0) mBoundProgram->setUniform4f(attenLoc, lp.range, lp.attenConstant, lp.attenLinear, lp.attenQuadratic);
        GLint typeLoc = mBoundProgram->getUniformLocation("uLightType" + idx);
        if (typeLoc >= 0) mBoundProgram->setUniform1f(typeLoc, static_cast<float>(l->getType()));
        GLint spotLoc = mBoundProgram->getUniformLocation("uLightSpotCos" + idx);
        if (spotLoc >= 0)
        {
            float innerCos = std::cos(degToRad(l->getSpotlightInnerAngle()));
            float outerCos = std::cos(degToRad(l->getSpotlightOuterAngle()));
            mBoundProgram->setUniform2f(spotLoc, innerCos, outerCos);
        }
        // Which local shadow map (if any) this light was given this frame -
        // see SceneShadows and shaders/shadow_local.glsl. Written for every
        // light, including -1, so a stale slot from a previous frame can
        // never leak in (the same trap uCsmNumCascades fell into).
        GLint slotLoc = mBoundProgram->getUniformLocation("uLightShadowSlot" + idx);
        if (slotLoc >= 0) mBoundProgram->setUniform1f(slotLoc, static_cast<float>(l->getShadowSlot()));
    }
    src.lightCount = lightCount;

    GLint countLoc = mBoundProgram->getUniformLocation("uLightCount");
    if (countLoc >= 0) mBoundProgram->setUniform1i(countLoc, static_cast<int>(lightCount));

    mBoundProgram->bindAutoConstants(*pass->getVertexProgramParameters(), src);
    mBoundProgram->bindAutoConstants(*pass->getFragmentProgramParameters(), src);

    // Scene-owned sun + ambient (see Scene::getSunLight()/getAmbientColour(),
    // RenderSystem::setSunLight()) - plain named uniforms (not the indexed
    // ACT_LIGHT_* array) since there's always exactly one sun, matching the
    // uLightDir/uSunColour/uAmbient names used by sun-lit materials. Keep
    // uSunColour distinct from deferred's per-pass uLightColour: the
    // deferred pipeline reuses one Pass for every light, and overwriting
    // uLightColour here made every point/spot light inherit the sun colour.
    // declares. Cheap no-op for programs that don't declare them (cached
    // uniform-location lookup, same as everything else in this function).
    if (mSunLight)
    {
        GLint dirLoc = mBoundProgram->getUniformLocation("uLightDir");
        if (dirLoc >= 0)
        {
            const Vec3& d = mSunLight->getDirection();
            mBoundProgram->setUniform3f(dirLoc, d.x, d.y, d.z);
        }
        GLint colLoc = mBoundProgram->getUniformLocation("uSunColour");
        if (colLoc >= 0)
        {
            const Vec3& c = mSunLight->getDiffuseColour();
            const float enabled = mSunLight->isVisible() ? 1.0f : 0.0f;
            mBoundProgram->setUniform3f(colLoc, c.x * enabled, c.y * enabled, c.z * enabled);
        }
    }
    GLint ambLoc = mBoundProgram->getUniformLocation("uAmbient");
    if (ambLoc >= 0)
        mBoundProgram->setUniform3f(ambLoc, mAmbientColour.x, mAmbientColour.y, mAmbientColour.z);
    GLint ambFillLoc = mBoundProgram->getUniformLocation("uAmbientFill");
    if (ambFillLoc >= 0)
        mBoundProgram->setUniform1f(ambFillLoc, mAmbientFill);

    // Plain named uniform (not ACT_CAMERA_POSITION, which needs a per-
    // material setNamedAutoConstant registration) - forward_lighting.glsl's
    // Blinn-Phong specular term needs a view direction per fragment.
    GLint camLoc = mBoundProgram->getUniformLocation("uCameraPosition");
    if (camLoc >= 0)
        mBoundProgram->setUniform3f(camLoc, mCameraWorldPosition.x, mCameraWorldPosition.y, mCameraWorldPosition.z);

    // GPU skinning (see RenderSystem::setBonePalette, RenderPipeline's
    // per-item ApplyItemBones) - same "cheap no-op if the shader doesn't
    // declare it" pattern as everything else in this function. uUseSkinning
    // lets one vertex shader serve both skinned and static submeshes without
    // a separate program (skinned math is skipped entirely on the CPU side
    // here already - mBonePalette is null for anything not driven by a
    // SkeletalAnimatorComponent - this uniform just tells the GLSL side).
    GLint useSkinLoc = mBoundProgram->getUniformLocation("uUseSkinning");
    if (mBonePalette && mBoneCount > 0)
    {
        GLint boneLoc = mBoundProgram->getUniformLocation("uBoneMatrices[0]");
        if (boneLoc >= 0) mBoundProgram->setUniformMat4Array(boneLoc, mBoneCount, mBonePalette);
        if (useSkinLoc >= 0) mBoundProgram->setUniform1i(useSkinLoc, 1);
    }
    else if (useSkinLoc >= 0)
    {
        mBoundProgram->setUniform1i(useSkinLoc, 0);
    }
}

void RenderSystem::renderFullscreenPass(Pass* pass, bool respectPassDepthState)
{
    applyPass(pass);
    if (!pass || !mBoundProgram) return;

    // Fullscreen deferred lighting still consumes camera matrices and CSM
    // state: it reconstructs world position from depth, selects a cascade
    // using main-camera view depth, then samples the sun shadow map.
    uploadCameraUniforms();

    // applyPass() already set the Pass's own depth state; only override it
    // when the caller wants the usual "covers everything" behaviour.
    if (!respectPassDepthState)
    {
        mStateCache->setDepthTest(false);
        mStateCache->setDepthMask(false);
    }
    mStateCache->setCullFace(false);

    // No vertex buffer bound: the shader synthesises the triangle from
    // gl_VertexID, so all that's needed is *a* VAO current on the context.
    mStateCache->bindGLVertexArray(mVAO);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void RenderSystem::addLight(Light* light)
{
    if (!light) return;
    //if (std::find(mLights.begin(), mLights.end(), light) == mLights.end())
    mLights.push_back(light);
}

void RenderSystem::removeLight(Light* light)
{
    auto it = std::find(mLights.begin(), mLights.end(), light);
    if (it != mLights.end()) mLights.erase(it);
}

void RenderSystem::clearLights()
{
    // Lights are non-owning pointers (owned by LightComponent), so just
    // clear the list — never delete them here.
    mLights.clear();
}

void RenderSystem::setStencilTest(bool enable)
{
    mStateCache->setStencilTest(enable);
}

void RenderSystem::setStencilFunc(CompareFunction func, int ref, unsigned int mask)
{
    glStencilFunc(compareFunctionToGL(func), ref, mask);
}

void RenderSystem::setStencilOp(StencilFace face, StencilOperation sfail, StencilOperation dpfail, StencilOperation dppass)
{
    glStencilOpSeparate(stencilFaceToGL(face), stencilOpToGL(sfail), stencilOpToGL(dpfail), stencilOpToGL(dppass));
}

void RenderSystem::setColorWriteEnabled(bool enabled)
{
    mStateCache->setColorWrite(enabled, enabled, enabled, enabled);
}

void RenderSystem::setDepthWrite(bool enabled)
{
    mStateCache->setDepthMask(enabled);
}

void RenderSystem::setDepthCheck(bool enabled)
{
    mStateCache->setDepthTest(enabled);
}

void RenderSystem::setDepthFunc(CompareFunction func)
{
    mStateCache->setDepthFunc(compareFunctionToGL(func));
}

void RenderSystem::setCullingMode(CullMode mode)
{
    mStateCache->setCullFace(mode != CULL_NONE);
    mStateCache->setCullFaceMode(cullModeToGL(mode));
}

void RenderSystem::setPolygonOffset(bool enabled, float factor, float units)
{
    mStateCache->setPolygonOffset(enabled, factor, units);
}

void RenderSystem::setBlend(bool enabled)
{
    mStateCache->setBlend(enabled);
}

void RenderSystem::setBlendFunc(SceneBlendFactor src, SceneBlendFactor dst)
{
    mStateCache->setBlendFunc(sceneBlendFactorToGL(src), sceneBlendFactorToGL(dst));
}

void RenderSystem::setRenderPipeline(RenderPipeline* pipeline)
{
    if (mPipeline == pipeline) return;
    delete mPipeline;
    mPipeline = pipeline;
}

void RenderSystem::renderQueue(RenderQueue& queue)
{
    if (mPipeline) mPipeline->render(*this, queue);
}

bool RenderSystem::canSplitQueue() const
{
    return mPipeline && mPipeline->canSplit();
}

void RenderSystem::renderQueueOpaque(RenderQueue& queue)
{
    if (mPipeline) mPipeline->renderOpaque(*this, queue);
}

void RenderSystem::renderQueueTransparent(RenderQueue& queue)
{
    if (mPipeline) mPipeline->renderTransparent(*this, queue);
}

void RenderSystem::renderSubMesh(SubMesh* subMesh, Material* material)
{
    renderSubMesh(subMesh, material, Technique::SCHEME_FORWARD, false);
}

void RenderSystem::renderSubMesh(SubMesh* subMesh, Material* material,
                                 Technique::Scheme scheme, bool fallbackToDefault)
{
    if (!subMesh || !subMesh->vertexData || !material) return;

    Technique* tech = material->getTechnique(scheme, fallbackToDefault);
    if (!tech) return;

    // Multi-pass materials (additive lighting, stencil shadow, outline, ...)
    // draw the same geometry once per Pass, each with its own state/program.
    for (Pass* pass : tech->getPasses())
        renderSubMeshWithPass(subMesh, pass);
}

void RenderSystem::renderSubMeshWithPass(SubMesh* subMesh, Pass* pass)
{
    applyPass(pass);

    if (!pass || !mBoundProgram) return;

    // uProj/uView uploaded once per program/camera-change (see uploadCameraUniforms).
    uploadCameraUniforms();
    mBoundProgram->setUniformMat4(mBoundProgram->getUniformLocation("uModel"), mModel);

    VertexData* vd = subMesh->vertexData;
    HardwareVertexBuffer* vb = vd->vertexBufferBinding->getBuffer(0);
    if (!vb) return;

    // Use the per-VertexData VAO (lazy-created, caches all attribute setup)
    // instead of re-issuing glEnableVertexAttribArray / glVertexAttribPointer
    // on every draw call. Falls back to the legacy global VAO path if the
    // per-VertexData VAO couldn't be created.
    GLuint vao = vd->getVAO();
    if (vao)
    {
        mStateCache->bindGLVertexArray(vao);
    }
    else
    {
        mStateCache->bindGLVertexArray(mVAO);
        mStateCache->bindGLBuffer(GL_ARRAY_BUFFER, vb->getGLBuffer());
        vd->vertexDeclaration->bind(0, vb->getVertexSize(), vb);
    }

    // Index buffer is intentionally NOT stored in the VAO — a shared vertex
    // buffer can be paired with different index buffers across sub-meshes,
    // so rebind it every draw (matching Ogre's approach).
    if (subMesh->indexData && subMesh->indexData->indexBuffer)
    {
        HardwareIndexBuffer* ib = subMesh->indexData->indexBuffer;
        mStateCache->bindGLBuffer(GL_ELEMENT_ARRAY_BUFFER, ib->getGLBuffer());
        glDrawElements(GL_TRIANGLES,
                       static_cast<GLsizei>(subMesh->indexData->indexCount),
                       ib->getType() == HardwareIndexBuffer::IT_16BIT ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT,
                       reinterpret_cast<void*>(subMesh->indexData->indexStart *
                           (ib->getType() == HardwareIndexBuffer::IT_16BIT ? 2 : 4)));
    }
    else
    {
        glDrawArrays(GL_TRIANGLES, static_cast<GLint>(vd->vertexStart),
                     static_cast<GLsizei>(vd->vertexCount));
    }
    ++mDrawCalls;

    // Only disable attribs on the legacy fallback path — the VAO path
    // encapsulates all attribute state and doesn't need it.
    if (!vao)
    {
        for (const auto& e : vd->vertexDeclaration->getElements())
            glDisableVertexAttribArray(VertexDeclaration::getAttribLocation(e.semantic, e.index));
    }
}

void RenderSystem::renderSubMeshInstanced(SubMesh* subMesh, Material* material,
    HardwareVertexBuffer* instanceBuffer, size_t instanceCount)
{
    renderSubMeshInstanced(subMesh, material, instanceBuffer, instanceCount,
                           Technique::SCHEME_FORWARD, false);
}

void RenderSystem::renderSubMeshInstanced(SubMesh* subMesh, Material* material,
    HardwareVertexBuffer* instanceBuffer, size_t instanceCount,
    Technique::Scheme scheme, bool fallbackToDefault)
{
    if (!subMesh || !subMesh->vertexData || !material || !instanceBuffer || instanceCount == 0) return;

    Technique* tech = material->getTechnique(scheme, fallbackToDefault);
    if (!tech) return;

    for (Pass* pass : tech->getPasses())
        renderSubMeshInstancedWithPass(subMesh, pass, instanceBuffer, instanceCount);
}

void RenderSystem::renderSubMeshInstancedWithPass(SubMesh* subMesh, Pass* pass,
    HardwareVertexBuffer* instanceBuffer, size_t instanceCount)
{
    applyPass(pass);

    if (!pass || !mBoundProgram) return;

    // uProj/uView uploaded once per program/camera-change (see uploadCameraUniforms).
    // No uModel here - the instanced vertex shader reads the per-instance
    // matrix from the attribute stream set up below instead.
    uploadCameraUniforms();

    VertexData* vd = subMesh->vertexData;
    HardwareVertexBuffer* vb = vd->vertexBufferBinding->getBuffer(0);
    if (!vb) return;

    // Use per-VertexData VAO for the mesh's base attributes, then layer
    // the per-instance matrix attributes on top each draw (they come from
    // a separate, frequently-changing instance buffer).
    GLuint vao = vd->getVAO();
    if (vao)
    {
        mStateCache->bindGLVertexArray(vao);
    }
    else
    {
        mStateCache->bindGLVertexArray(mVAO);
        mStateCache->bindGLBuffer(GL_ARRAY_BUFFER, vb->getGLBuffer());
        vd->vertexDeclaration->bind(0, vb->getVertexSize(), vb);
    }

    // Per-instance world matrix: 4 consecutive vec4 attributes (one mat4,
    // column-major to match Mat4::x[16]), advanced once per instance rather
    // than once per vertex.
    mStateCache->bindGLBuffer(GL_ARRAY_BUFFER, instanceBuffer->getGLBuffer());
    GLsizei instanceStride = static_cast<GLsizei>(instanceBuffer->getVertexSize());
    for (unsigned int col = 0; col < 4; ++col)
    {
        unsigned int loc = INSTANCE_MATRIX_ATTRIB_BASE + col;
        glEnableVertexAttribArray(loc);
        glVertexAttribPointer(loc, 4, GL_FLOAT, GL_FALSE, instanceStride,
            reinterpret_cast<void*>(static_cast<size_t>(col) * 4 * sizeof(float)));
        glVertexAttribDivisor(loc, 1);
    }

    if (subMesh->indexData && subMesh->indexData->indexBuffer)
    {
        HardwareIndexBuffer* ib = subMesh->indexData->indexBuffer;
        mStateCache->bindGLBuffer(GL_ELEMENT_ARRAY_BUFFER, ib->getGLBuffer());
        glDrawElementsInstanced(GL_TRIANGLES,
                       static_cast<GLsizei>(subMesh->indexData->indexCount),
                       ib->getType() == HardwareIndexBuffer::IT_16BIT ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT,
                       reinterpret_cast<void*>(subMesh->indexData->indexStart *
                           (ib->getType() == HardwareIndexBuffer::IT_16BIT ? 2 : 4)),
                       static_cast<GLsizei>(instanceCount));
    }
    else
    {
        glDrawArraysInstanced(GL_TRIANGLES, static_cast<GLint>(vd->vertexStart),
                     static_cast<GLsizei>(vd->vertexCount), static_cast<GLsizei>(instanceCount));
    }
    ++mDrawCalls;

    // Per-instance attribs always need cleanup (they're set every draw from
    // the volatile instance buffer). Base attribs only need cleanup on the
    // legacy fallback path (VAO encapsulates them otherwise).
    if (!vao)
    {
        for (const auto& e : vd->vertexDeclaration->getElements())
            glDisableVertexAttribArray(VertexDeclaration::getAttribLocation(e.semantic, e.index));
    }
    for (unsigned int col = 0; col < 4; ++col)
    {
        unsigned int loc = INSTANCE_MATRIX_ATTRIB_BASE + col;
        glDisableVertexAttribArray(loc);
        glVertexAttribDivisor(loc, 0);
    }
}

DepthBuffer* RenderSystem::createDepthBuffer(int width, int height, bool asTexture)
{
    DepthBuffer* db = new DepthBuffer(width, height, asTexture);
    if (db->create())
    {
        mDepthBuffers.push_back(db);
        return db;
    }
    delete db;
    return nullptr;
}

void RenderSystem::bindDepthBuffer(DepthBuffer* db)
{
    if (db) db->bind();
}

void RenderSystem::unbindDepthBuffer()
{
    mStateCache->bindGLFrameBuffer(GL_FRAMEBUFFER, 0);
}

HardwareOcclusionQuery* RenderSystem::createOcclusionQuery()
{
    HardwareOcclusionQuery* q = new HardwareOcclusionQuery();
    mOcclusionQueries.push_back(q);
    return q;
}

void RenderSystem::destroyOcclusionQuery(HardwareOcclusionQuery* q)
{
    auto it = std::find(mOcclusionQueries.begin(), mOcclusionQueries.end(), q);
    if (it != mOcclusionQueries.end())
    {
        mOcclusionQueries.erase(it);
        delete q;
    }
}

} // namespace Aurora
