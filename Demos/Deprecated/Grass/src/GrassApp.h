/** ****************************************************************************
  Aurora Grass Demo - SDL/OpenGL application.
**************************************************************************** */
#ifndef __GrassApp_H__
#define __GrassApp_H__

#include "Aurora/RenderSystem.h"
#include "Aurora/Mesh.h"
#include "Aurora/Math.h"
#include "Aurora/Batch.h"
#include "Aurora/PostProcess.h"
#include "Aurora/Platform/PlatformWindow.h"
#include "Aurora/Platform/WindowRenderTarget.h"
#include "Camera.h"
#include "CameraMan.h"
#include <vector>

namespace Aurora
{

class RenderTexture;

class GrassApp
{
public:
    GrassApp();
    ~GrassApp();

    bool setup();
    void run();
    void release();

private:
    void createMaterials();
    void createGrassMesh();
    void createGroundMesh();
    void setupCamera();
    void setupLight();
    void setupPostProcess();
    void resizeSceneTargets(int width, int height);
    void handlePostProcessToggleKeys();

    Platform::PlatformWindow* mWindow;
    Platform::WindowRenderTarget* mWindowTarget;
    Viewport* mViewport;
    RenderSystem* mRenderSystem;
    Mesh* mGrassMesh;
    Mesh* mGroundMesh;
    SubMesh* mGroundSubMesh;
    Material* mGrassMaterial;
    Material* mGroundMaterial;
    Camera mCamera;
    CameraMan mCameraMan;
    BatchRenderer* mBatch;
    std::vector<Mat4> mGrassInstances;
    float mTime;
    float mLightPhase;

    // HDR scene target + toggleable post-process chain (bloom, SSAO, tonemap, FXAA).
    RenderTexture* mSceneRT;
    PostProcessChain* mPostProcess;
    int mSceneRTWidth, mSceneRTHeight;
};

} // namespace Aurora

#endif
