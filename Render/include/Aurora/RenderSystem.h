/** ****************************************************************************
  OpenGL 3.3 render system. Knows nothing about windows or platform - a
  current GL context must already exist (see Aurora::Platform::PlatformWindow).
  Uses Aurora-style low-level objects: GpuProgram, Texture, Material, Pass,
  HardwareOcclusionQuery, DepthBuffer, GLStateCacheManager.
**************************************************************************** */
#ifndef __RenderSystem_H__
#define __RenderSystem_H__

#include "Aurora/OpenGL.h"
#include "Aurora/Math.h"
#include "Aurora/GpuProgram.h"
#include <string>
#include <vector>


namespace Aurora
{

class Mesh;
class SubMesh;
class Material;
class Pass;
class HardwareVertexBuffer;
class DepthBuffer;
class HardwareOcclusionQuery;
class GLStateCacheManager;
class RenderTarget;
class Viewport;
class Light;
class RenderPipeline;
class RenderQueue;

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

    // Render target support
    void setRenderTarget(RenderTarget* target);

    // Render a SubMesh with a given material - iterates every Pass of the
    // material's Technique (multi-pass materials, e.g. stencil shadow or
    // additive lighting, just work).
    void renderSubMesh(SubMesh* subMesh, Material* material);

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
    void renderFullscreenPass(Pass* pass);

    // Lights feeding ACT_LIGHT_* auto-constants. Non-owning: caller (today a
    // demo, later a SceneManager) keeps creating/destroying the Light.
    void addLight(Light* light);
    void removeLight(Light* light);
    void clearLights();

    // Stencil shadow support.
    // setStencilState: enables/disables stencil test and sets func + two-sided ops.
    // Pass face=GL_FRONT_AND_BACK to set the same ops for both faces, or call
    // twice with GL_FRONT / GL_BACK for Carmack's-reverse or z-pass two-sided.
    void setStencilTest(bool enable);
    void setStencilFunc(GLenum func, GLint ref, GLuint mask);
    void setStencilOp(GLenum face, GLenum sfail, GLenum dpfail, GLenum dppass);
    void setColorWriteEnabled(bool enabled);
    void setDepthWrite(bool enabled);
    const std::vector<Light*>& getLights() const { return mLights; }

    // Pipeline is a swappable strategy (forward/deferred/...); RenderSystem
    // owns whatever is set here and defaults to ForwardPipeline.
    void setRenderPipeline(RenderPipeline* pipeline);
    RenderPipeline* getRenderPipeline() const { return mPipeline; }
    void renderQueue(RenderQueue& queue);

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

    GLStateCacheManager* getStateCacheManager() const { return mStateCache; }

private:
    int mWidth, mHeight;
    GLStateCacheManager* mStateCache;
    GLuint mVAO;

    Mat4 mProjection, mView, mModel;
    Mat4 mTextureViewProj;
    float mTime = 0.0f;
    LinkedProgram* mBoundProgram;
    float mClearDepth = 1.0f;
    int mClearStencil = 0;

    std::vector<DepthBuffer*> mDepthBuffers;
    std::vector<HardwareOcclusionQuery*> mOcclusionQueries;
    std::vector<Light*> mLights;
    RenderPipeline* mPipeline;

    void renderSubMeshWithPass(SubMesh* subMesh, Pass* pass);
    void renderSubMeshInstancedWithPass(SubMesh* subMesh, Pass* pass, HardwareVertexBuffer* instanceBuffer, size_t instanceCount);
};

} // namespace Aurora

#endif
