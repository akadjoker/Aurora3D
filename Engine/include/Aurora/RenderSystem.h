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
#include <string>
#include <vector>
#include <unordered_map>


namespace Aurora
{

class Mesh;
class SubMesh;
class Material;
class Pass;
class DepthBuffer;
class HardwareOcclusionQuery;
class GLStateCacheManager;
class RenderTarget;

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

    void setProjection(const Mat4& proj);
    void setView(const Mat4& view);
    void setModel(const Mat4& model);

    // Render target support
    void setRenderTarget(RenderTarget* target);

    // Render a SubMesh with a given material (pass 0 used by default)
    void renderSubMesh(SubMesh* subMesh, Material* material);

    // Apply pass state (program, textures, depth/blend/cull) via state cache
    void applyPass(Pass* pass);

    // Depth buffer / FBO helpers
    DepthBuffer* createDepthBuffer(int width, int height, bool asTexture = false);
    void bindDepthBuffer(DepthBuffer* db);
    void unbindDepthBuffer();

    // Occlusion query helper
    HardwareOcclusionQuery* createOcclusionQuery();
    void destroyOcclusionQuery(HardwareOcclusionQuery* q);

    // Uniform helpers - por nome (faz lookup no cache)
    void setUniformMat4(const std::string& name, const Mat4& m);
    void setUniform3f(const std::string& name, float x, float y, float z);
    void setUniform1f(const std::string& name, float v);
    void setUniform1i(const std::string& name, int v);

    // Uniform helpers - por location (salta o lookup de string)
    void setUniformMat4(GLint loc, const Mat4& m);
    void setUniform3f(GLint loc, float x, float y, float z);
    void setUniform1f(GLint loc, float v);
    void setUniform1i(GLint loc, int v);

    int getWidth() const { return mWidth; }
    int getHeight() const { return mHeight; }

    GLStateCacheManager* getStateCacheManager() const { return mStateCache; }

private:
    void applyPassParameters(Pass* pass);
    GLint getUniformLocation(const std::string& name);

    int mWidth, mHeight;
    GLStateCacheManager* mStateCache;
    GLuint mVAO;  // core profile requires a bound VAO for vertex attrib state

    Mat4 mProjection, mView, mModel;
    GLuint mBoundProgram;  // currently bound program for uniform helpers
    float mClearDepth = 1.0f;
    int mClearStencil = 0;

    // glGetUniformLocation does a driver-side name lookup; programs are
    // never relinked after creation, so a location is valid for its lifetime.
    std::unordered_map<GLuint, std::unordered_map<std::string, GLint>> mUniformLocationCache;

    std::vector<DepthBuffer*> mDepthBuffers;
    std::vector<HardwareOcclusionQuery*> mOcclusionQueries;
};

} // namespace Aurora

#endif
