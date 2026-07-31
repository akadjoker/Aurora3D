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
}

void RenderSystem::setView(const Mat4& view)
{
    mView = view;
}

void RenderSystem::setModel(const Mat4& model)
{
    mModel = model;
}

void RenderSystem::setRenderTarget(RenderTarget* target)
{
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
    for (const auto& tu : pass->getTextureUnits())
    {
        Texture* tex = tu.activeTexture();
        if (tex)
        {
            mStateCache->bindGLTexture(tex->getType(), tu.unit, tex->getHandle());
            mBoundProgram->setUniform1i(mBoundProgram->getUniformLocation(tu.samplerName), tu.unit);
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
    src.cameraPosition = mView.inverted().getTrans();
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
    }
    src.lightCount = lightCount;

    mBoundProgram->bindAutoConstants(*pass->getVertexProgramParameters(), src);
    mBoundProgram->bindAutoConstants(*pass->getFragmentProgramParameters(), src);
}

void RenderSystem::renderFullscreenPass(Pass* pass)
{
    applyPass(pass);
    if (!pass || !mBoundProgram) return;

    mStateCache->setDepthTest(false);
    mStateCache->setDepthMask(false);
    mStateCache->setCullFace(false);

    // No vertex buffer bound: the shader synthesises the triangle from
    // gl_VertexID, so all that's needed is *a* VAO current on the context.
    mStateCache->bindGLVertexArray(mVAO);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void RenderSystem::addLight(Light* light)
{
    if (!light) return;
    if (std::find(mLights.begin(), mLights.end(), light) == mLights.end())
        mLights.push_back(light);
}

void RenderSystem::removeLight(Light* light)
{
    auto it = std::find(mLights.begin(), mLights.end(), light);
    if (it != mLights.end()) mLights.erase(it);
}

void RenderSystem::clearLights()
{
    mLights.clear();
}

void RenderSystem::setStencilTest(bool enable)
{
    mStateCache->setStencilTest(enable);
}

void RenderSystem::setStencilFunc(GLenum func, GLint ref, GLuint mask)
{
    glStencilFunc(func, ref, mask);
}

void RenderSystem::setStencilOp(GLenum face, GLenum sfail, GLenum dpfail, GLenum dppass)
{
    glStencilOpSeparate(face, sfail, dpfail, dppass);
}

void RenderSystem::setColorWriteEnabled(bool enabled)
{
    mStateCache->setColorWrite(enabled, enabled, enabled, enabled);
}

void RenderSystem::setDepthWrite(bool enabled)
{
    mStateCache->setDepthMask(enabled);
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

void RenderSystem::renderSubMesh(SubMesh* subMesh, Material* material)
{
    if (!subMesh || !subMesh->vertexData || !material) return;

    Technique* tech = material->getTechnique();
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

    // Set per-frame transform uniforms via LinkedProgram (cached locations)
    mBoundProgram->setUniformMat4(mBoundProgram->getUniformLocation("uProj"), mProjection);
    mBoundProgram->setUniformMat4(mBoundProgram->getUniformLocation("uView"), mView);
    mBoundProgram->setUniformMat4(mBoundProgram->getUniformLocation("uModel"), mModel);

    VertexData* vd = subMesh->vertexData;
    HardwareVertexBuffer* vb = vd->vertexBufferBinding->getBuffer(0);
    if (!vb) return;

    // Ensure our VAO is bound (the 2D batch renderer uses its own VAO and
    // may have left it bound); attributes below are set on this VAO.
    mStateCache->bindGLVertexArray(mVAO);

    mStateCache->bindGLBuffer(GL_ARRAY_BUFFER, vb->getGLBuffer());
    vd->vertexDeclaration->bind(0, vb->getVertexSize(), vb);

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

    for (const auto& e : vd->vertexDeclaration->getElements())
    {
        glDisableVertexAttribArray(VertexDeclaration::getAttribLocation(e.semantic, e.index));
    }
}

void RenderSystem::renderSubMeshInstanced(SubMesh* subMesh, Material* material,
    HardwareVertexBuffer* instanceBuffer, size_t instanceCount)
{
    if (!subMesh || !subMesh->vertexData || !material || !instanceBuffer || instanceCount == 0) return;

    Technique* tech = material->getTechnique();
    if (!tech) return;

    for (Pass* pass : tech->getPasses())
        renderSubMeshInstancedWithPass(subMesh, pass, instanceBuffer, instanceCount);
}

void RenderSystem::renderSubMeshInstancedWithPass(SubMesh* subMesh, Pass* pass,
    HardwareVertexBuffer* instanceBuffer, size_t instanceCount)
{
    applyPass(pass);

    if (!pass || !mBoundProgram) return;

    // No uModel here - the instanced vertex shader reads the per-instance
    // matrix from the attribute stream set up below instead.
    mBoundProgram->setUniformMat4(mBoundProgram->getUniformLocation("uProj"), mProjection);
    mBoundProgram->setUniformMat4(mBoundProgram->getUniformLocation("uView"), mView);

    VertexData* vd = subMesh->vertexData;
    HardwareVertexBuffer* vb = vd->vertexBufferBinding->getBuffer(0);
    if (!vb) return;

    mStateCache->bindGLVertexArray(mVAO);

    mStateCache->bindGLBuffer(GL_ARRAY_BUFFER, vb->getGLBuffer());
    vd->vertexDeclaration->bind(0, vb->getVertexSize(), vb);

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

    for (const auto& e : vd->vertexDeclaration->getElements())
        glDisableVertexAttribArray(VertexDeclaration::getAttribLocation(e.semantic, e.index));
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
