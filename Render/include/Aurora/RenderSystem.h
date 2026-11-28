/** ****************************************************************************
  OpenGL 3.3 render system. Knows nothing about windows or platform - a
  current GL context must already exist (see Aurora::Platform::Device).
  Uses Aurora-style low-level objects: GpuProgram, Texture, Material, Pass,
  HardwareOcclusionQuery, DepthBuffer.
  No OpenGL types in this public API (see Material.h's CompareFunction /
  StencilOperation / StencilFace) - GLStateCacheManager is an implementation
  detail RenderSystem owns and callers never see or need.
**************************************************************************** */
#ifndef __RenderSystem_H__
#define __RenderSystem_H__

#include "Aurora/Math.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Material.h"
#include <string>
#include <vector>


namespace Aurora
{

class Mesh;
class SubMesh;
class HardwareVertexBuffer;
class DepthBuffer;
class HardwareOcclusionQuery;
class GLStateCacheManager;
class RenderTarget;
class Viewport;
class Light;
class RenderPipeline;
class RenderQueue;
class CascadedShadowMap;
class ImageBasedLighting;

class RenderSystem
{
public:
    RenderSystem();
    ~RenderSystem();

    // Assumes a current GL context with all entry points already loaded
    // (e.g. via glad) by whoever created the window/context.
    // enableGLDebug registers a KHR_debug/ARB_debug_output callback (routed
    // through Aurora::Log) if the context and driver support it.
    bool initialize(int width, int height, bool enableGLDebug = false);
    void shutdown();

    void setClearColor(float r, float g, float b, float a);
    void setClearDepth(float depth);
    void setClearStencil(int stencil);

    // Flags mirror Ogre's clear(FrameBufferType) - only clear what changed.
    void clear(bool colour = true, bool depth = true, bool stencil = false);

    void setViewport(int x, int y, int w, int h);
    // Converts the viewport's relative rect to actual pixels (against its
    // target's *current* size, so this stays correct across a resize) and
    // enables the scissor test only if it doesn't cover the whole target.
    void setViewport(Viewport* viewport);

    void setProjection(const Mat4& proj);
    void setView(const Mat4& view);
    void setModel(const Mat4& model);

    // Auto-constant sources. setTime advances ACT_TIME; setTextureViewProj feeds
    // ACT_TEXTURE_VIEWPROJ_MATRIX (projective texturing / RTT reflection).
    void setTime(float t) { mTime = t; }
    void setTextureViewProj(const Mat4& m) { mTextureViewProj = m; }

    // World-space clip plane (normal.xyz, d - plane equation normal.dot(p) +
    // d >= 0 keeps a fragment, < 0 discards it), uploaded as the fixed-name
    // uniform uClipPlane every draw (same no-material-declares-it pattern as
    // uModel/uCameraPosition) - a shader that doesn't declare it just doesn't
    // get it set. Used by planar water reflection/refraction passes to cut
    // scene geometry precisely at the water line instead of only hiding whole
    // GameObjects.
    //
    // A zero normal means "no clipping" - one uniform carries both the plane
    // and the on/off state. The test is on the NORMAL, not d: d == 0 is a
    // perfectly valid plane (one through the origin), so keying off it would
    // silently disable clipping for water sitting at exactly that height.
    // Flat, unshaded output - Scene::RM_UNLIT. Uploaded as uUnlit; a shader
    // that doesn't declare it simply ignores it.
    void setUnlit(bool unlit) { mUnlit = unlit; }
    bool getUnlit() const { return mUnlit; }

    void setClipPlane(const Vec4& plane) { mClipPlane = plane; }
    void disableClipPlane() { mClipPlane = Vec4(0.0f, 0.0f, 0.0f, 0.0f); }

    // Render target support. The current target and viewport are tracked so
    // that a pass which redirects rendering (the CSM cascade loop, a water
    // RTT) can put back exactly what the caller had, instead of every caller
    // having to re-bind the screen afterwards.
    void setRenderTarget(RenderTarget* target);
    RenderTarget* getRenderTarget() const { return mCurrentTarget; }
    void getViewport(int& x, int& y, int& w, int& h) const
    { x = mViewportX; y = mViewportY; w = mViewportW; h = mViewportH; }

    // Render a SubMesh with a given material - iterates every Pass of the
    // material's Technique (multi-pass materials, e.g. stencil shadow or
    // additive lighting, just work).
    void renderSubMesh(SubMesh* subMesh, Material* material);
    void renderSubMesh(SubMesh* subMesh, Material* material,
                       Technique::Scheme scheme, bool fallbackToDefault = false);

    // Hardware-instanced draw (Ogre's InstanceManager::HWInstancingBasic
    // technique): one draw call renders subMesh instanceCount times, with
    // each instance's world matrix read from instanceBuffer instead of the
    // uModel uniform. instanceBuffer must hold instanceCount consecutive
    // mat4s (16 floats each, column-major - a Mat4::x[16] array), bound as 4
    // per-instance vec4 attributes at locations 4-7 (glVertexAttribDivisor).
    // The Pass's vertex shader must read those instead of declaring uModel,
    // e.g. layout(location=4..7) in vec4 iModelCol0..3.
    void renderSubMeshInstanced(SubMesh* subMesh, Material* material,
                                HardwareVertexBuffer* instanceBuffer, size_t instanceCount);
    void renderSubMeshInstanced(SubMesh* subMesh, Material* material,
                                HardwareVertexBuffer* instanceBuffer, size_t instanceCount,
                                Technique::Scheme scheme, bool fallbackToDefault = false);

    // First free vertex attribute location after every semantic
    // VertexDeclaration/getAttribLocation() can produce (see its table) -
    // renderSubMeshInstanced's per-instance matrix uses this and the next 3.
    static const unsigned int INSTANCE_MATRIX_ATTRIB_BASE = 11;

    // Apply pass state (program, textures, depth/blend/cull) via state cache
    void applyPass(Pass* pass);

    // Draws a single full-viewport triangle with no vertex buffer (positions
    // generated in the vertex shader from gl_VertexID) - the standard way to
    // run a screen-space shader (tonemap, blur, SSAO, FXAA, ...). Depth test/
    // write are forced off regardless of the Pass's own settings, since
    // full-screen passes never want to touch the depth buffer.
    // respectPassDepthState: by default depth test/write are forced off (a
    // fullscreen effect covers everything). A sky drawn AFTER opaque geometry
    // needs the opposite - its own LEQUAL test, so occluded sky pixels are
    // rejected instead of overwriting the scene.
    void renderFullscreenPass(Pass* pass, bool respectPassDepthState = false);

    // Lights feeding ACT_LIGHT_* auto-constants. Non-owning: caller (today a
    // demo, later a SceneManager) keeps creating/destroying the Light.
    void addLight(Light* light);
    void removeLight(Light* light);
    void clearLights();

    // Stencil shadow support.
    // setStencilFunc/setStencilOp: pass face=SF_FRONT_AND_BACK to set the same
    // ops for both faces, or call twice with SF_FRONT / SF_BACK for
    // Carmack's-reverse or z-pass two-sided counting.
    void setStencilTest(bool enable);
    void setStencilFunc(CompareFunction func, int ref, unsigned int mask);
    void setStencilOp(StencilFace face, StencilOperation sfail, StencilOperation dpfail, StencilOperation dppass);
    void setColorWriteEnabled(bool enabled);
    void setDepthWrite(bool enabled);

    // The rest of a Pass's cached state, exposed directly for callers that
    // want to draw outside the normal material pipeline (e.g. a debug
    // overlay via renderSubMesh()) without reaching past RenderSystem for it.
    void setDepthCheck(bool enabled);
    void setDepthFunc(CompareFunction func);
    void setCullingMode(CullMode mode);
    // See Pass::setDepthBias() - biases depth values toward (positive) or
    // away from (negative) the camera to win/lose ties against geometry
    // already in the depth buffer at the same position.
    void setPolygonOffset(bool enabled, float factor = 0.0f, float units = 0.0f);
    void setBlend(bool enabled);
    void setBlendFunc(SceneBlendFactor src, SceneBlendFactor dst);

    const std::vector<Light*>& getLights() const { return mLights; }

    // The Scene's single directional sun + ambient colour (see
    // Scene::getSunLight()/getAmbientColour()) - uploaded to uLightDir/
    // uSunColour/uAmbient by applyPass() whenever the bound program
    // declares them, same dedup-free "cheap uniform-location lookup, skip
    // if not found" pattern the per-draw light-array loop already uses.
    // Non-owning: Scene keeps living past any one RenderSystem::render() call.
    void setSunLight(const Light* sun) { mSunLight = sun; }
    const Light* getSunLight() const { return mSunLight; }
    void setAmbientColour(const Vec3& c) { mAmbientColour = c; }
    const Vec3& getAmbientColour() const { return mAmbientColour; }
    void setImageBasedLighting(const ImageBasedLighting* ibl) { mIBL = ibl; }
    const ImageBasedLighting* getImageBasedLighting() const { return mIBL; }
    void setIBLIntensity(float intensity) { mIBLIntensity = intensity < 0.0f ? 0.0f : intensity; }
    float getIBLIntensity() const { return mIBLIntensity; }

    // Quanto do ambiente chapado (setAmbientColour) SOBREVIVE ao IBL.
    //
    // O termo indirecto é uma escolha entre fontes - lightmap, senão IBL,
    // senão ambiente chapado - por isso montar um environment map desliga o
    // ambiente por completo. Fisicamente é o correcto (o IBL já É a luz
    // indirecta, somar o outro por cima é contá-la duas vezes), mas quando o
    // IBL de um sítio dá quase nada nas direcções que uma zona em sombra vê,
    // essa zona vai a preto e nada no setAmbientColour a levanta.
    //
    // Isto é a válvula de escape: 0 (o default) mantém o comportamento
    // físico, 1 volta a somar o ambiente inteiro por cima do IBL. Está
    // escalado pelo AO do material, por isso é um piso de luz e não uma
    // lavagem plana - os recantos continuam mais escuros que as superfícies
    // abertas.
    void setAmbientFill(float fill) { mAmbientFill = fill < 0.0f ? 0.0f : fill; }
    float getAmbientFill() const { return mAmbientFill; }

    // GPU skinning bone palette for the NEXT draw call (see RenderPipeline's
    // per-item ApplyItemBones, MeshRenderer::setBonePalette) - non-owning,
    // uploaded to uBoneMatrices[]/uUseSkinning by applyPass() whenever the
    // bound program declares them. palette=nullptr/count=0 (every non-
    // skinned item) is a cheap no-op, same "skip if the shader doesn't
    // declare it" pattern as the light array/sun/ambient uniforms.
    // Clamped to AURORA_MAX_BONES: the shader's uBoneMatrices[] is exactly
    // that long, so uploading more would write past it, and a skeleton with
    // more bones than the array is a content limit to report, not a crash.
    void setBonePalette(const Mat4* palette, int count)
    {
        mBonePalette = palette;
        mBoneCount = count > (int)AURORA_MAX_BONES ? (int)AURORA_MAX_BONES : count;
    }

    // Local (point/spot) light shadow maps, filled by SceneShadows and read
    // through shaders/shadow_local.glsl by BOTH the forward and deferred
    // paths. Non-owning, same convention as setShadowMap(). Two slots each -
    // a light without a slot simply doesn't cast (Light::getShadowSlot()).
    void setPointShadowMap(int slot, Texture* cube)
    { if (slot >= 0 && slot < 2) mPointShadowMaps[slot] = cube; }
    void setSpotShadowMap(int slot, Texture* map, const Mat4& viewProj)
    { if (slot >= 0 && slot < 2) { mSpotShadowMaps[slot] = map; mSpotShadowMat[slot] = viewProj; } }
    void clearLocalShadowMaps()
    { for (int i = 0; i < 2; ++i) { mPointShadowMaps[i] = nullptr; mSpotShadowMaps[i] = nullptr; } }
    void setLocalShadowBias(float bias) { mLocalShadowBias = bias; }

    // Cascaded shadow map read by any material's shader declaring the
    // uCsm* uniforms (see assets/shaders/shadow_csm.glsl) - both
    // ForwardPipeline and DeferredPipeline draws see the same one, matching
    // every frame's Scene::updateShadowMaps() call. Non-owning: the caller
    // (a demo, or later Scene) keeps creating/destroying it, same
    // convention as lights. Uniforms are uploaded automatically alongside
    // uProj/uView (see uploadCameraUniforms()) - a shader that doesn't
    // declare them pays nothing beyond the failed getUniformLocation()
    // lookups already happening for uModel/uProj/uView.
    void setShadowMap(CascadedShadowMap* csm) { mShadowMap = csm; }
    CascadedShadowMap* getShadowMap() const { return mShadowMap; }

    // Tinta cada fragmento com a cor da cascata que o sombreia
    // (vermelho/verde/azul/amarelo, perto para longe). Vive aqui e não no
    // pipeline porque a decisão é do shader lit: em forward é a standard.frag
    // que lê uDebugShowCascades, e uma flag na ForwardPipeline não chegava
    // lá. DeferredPipeline tem a sua própria cópia, que escreve no seu
    // fullscreen pass.
    void setDebugShowCascades(bool show) { mDebugShowCascades = show; }
    bool getDebugShowCascades() const { return mDebugShowCascades; }

    // Pipeline is a swappable strategy (forward/deferred/...); RenderSystem
    // owns whatever is set here and defaults to ForwardPipeline.
    void setRenderPipeline(RenderPipeline* pipeline);
    RenderPipeline* getRenderPipeline() const { return mPipeline; }
    void renderQueue(RenderQueue& queue);
    // Two-part form (see RenderPipeline::canSplit) - lets a caller draw
    // something between the opaque and transparent halves, which a
    // depth-tested sky needs. Falls back to drawing everything in the opaque
    // call when the active pipeline can't split.
    bool canSplitQueue() const;
    void renderQueueOpaque(RenderQueue& queue);
    void renderQueueTransparent(RenderQueue& queue);

    // Depth buffer / FBO helpers
    DepthBuffer* createDepthBuffer(int width, int height, bool asTexture = false);
    void bindDepthBuffer(DepthBuffer* db);
    void unbindDepthBuffer();

    // Occlusion query helper
    HardwareOcclusionQuery* createOcclusionQuery();
    void destroyOcclusionQuery(HardwareOcclusionQuery* q);

    int getWidth() const { return mWidth; }
    int getHeight() const { return mHeight; }

    // Current frame's camera matrices, as last set via setProjection/setView -
    // used by screen-space passes (SSAO) that need to reconstruct view-space
    // position from depth after the opaque scene pass already set these.
    const Mat4& getProjection() const { return mProjection; }
    const Mat4& getView() const { return mView; }

    // Lightweight per-frame counters for a stats HUD. drawCalls counts
    // actual glDraw*() calls (renderSubMesh/renderSubMeshInstanced);
    // programSwitches/textureSwitches come straight from the state cache
    // (real GL switches, not every bind request). Call resetFrameStats()
    // once per frame, typically right after clear().
    struct FrameStats
    {
        size_t drawCalls = 0;
        size_t programSwitches = 0;
        size_t textureSwitches = 0;
    };
    void resetFrameStats();
    FrameStats getFrameStats() const;

private:
    int mWidth, mHeight;
    GLStateCacheManager* mStateCache;
    GLuint mVAO;
    size_t mDrawCalls = 0;

    Mat4 mProjection, mView, mModel;
    Mat4 mTextureViewProj;
    // mView's translation column, as a real world-space position (i.e.
    // mView.inverted().getTrans()) - cached in setView() instead of
    // recomputed by applyPass() on every single draw call. A full 4x4
    // general inverse is real, measurable CPU cost (dozens of
    // multiply-adds) for a value that only changes once per setView() call
    // (once per frame for the main camera, once per CSM cascade for the
    // shadow passes) - paying it per-draw-call scales the cost with draw
    // call count for no reason, which is exactly backwards from what you'd
    // want when draw call count is already a real bottleneck.
    Vec3 mCameraWorldPosition;
    float mTime = 0.0f;
    Vec4 mClipPlane = Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    bool mUnlit = false;
    Texture* mPointShadowMaps[2] = {nullptr, nullptr};
    Texture* mSpotShadowMaps[2] = {nullptr, nullptr};
    Mat4 mSpotShadowMat[2];
    float mLocalShadowBias = 0.005f;
    RenderTarget* mCurrentTarget = nullptr;
    int mViewportX = 0, mViewportY = 0, mViewportW = 0, mViewportH = 0;
    LinkedProgram* mBoundProgram;
    float mClearDepth = 1.0f;
    int mClearStencil = 0;

    // Camera uniform dedup: uProj/uView are the same for every object in a
    // frame, so we upload them once per (program, cameraVersion) pair instead
    // of once per draw call.  mCameraUniformVersion increments whenever
    // setProjection/setView changes the matrices; mCameraUniformProgram /
    // mCameraUniformUploadedVersion track what was last uploaded to the
    // currently bound program.
    unsigned int mCameraUniformVersion = 0;
    unsigned int mCameraUniformUploadedVersion = 0;
    GLuint mCameraUniformProgram = 0;

    void uploadCameraUniforms();

    std::vector<DepthBuffer*> mDepthBuffers;
    std::vector<HardwareOcclusionQuery*> mOcclusionQueries;
    std::vector<Light*> mLights;
    const Light* mSunLight = nullptr;
    Vec3 mAmbientColour{0.0f, 0.0f, 0.0f};
    const Mat4* mBonePalette = nullptr;
    int mBoneCount = 0;
    RenderPipeline* mPipeline;
    CascadedShadowMap* mShadowMap = nullptr;
    bool mDebugShowCascades = false;
    const ImageBasedLighting* mIBL = nullptr;
    float mIBLIntensity = 1.0f;
    float mAmbientFill = 0.0f;

    void renderSubMeshWithPass(SubMesh* subMesh, Pass* pass);
    void renderSubMeshInstancedWithPass(SubMesh* subMesh, Pass* pass, HardwareVertexBuffer* instanceBuffer, size_t instanceCount);
};

} // namespace Aurora

#endif
