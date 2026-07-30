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
    : mWidth(0), mHeight(0), mStateCache(nullptr), mVAO(0), mBoundProgram(nullptr)
{
    mProjection = Mat4();
    mView = Mat4();
    mModel = Mat4();
}

RenderSystem::~RenderSystem()
{
    shutdown();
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
    if (mask) glClear(mask);
}

void RenderSystem::setViewport(int x, int y, int w, int h)
{
    mStateCache->setGLViewport(x, y, w, h);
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
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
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
    mBoundProgram->bindAutoConstants(*pass->getVertexProgramParameters(), src);
    mBoundProgram->bindAutoConstants(*pass->getFragmentProgramParameters(), src);
}

void RenderSystem::renderSubMesh(SubMesh* subMesh, Material* material)
{
    if (!subMesh || !subMesh->vertexData) return;

    Pass* pass = material ? material->getBestPass() : nullptr;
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
        int loc = 0;
        switch (e.semantic)
        {
            case VES_POSITION: loc = 0; break;
            case VES_NORMAL: loc = 1; break;
            case VES_COLOR: loc = 2; break;
            case VES_TEXTURE_COORDINATES: loc = 3 + e.index; break;
            case VES_TANGENT: loc = 8; break;
        }
        glDisableVertexAttribArray(loc);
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
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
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
