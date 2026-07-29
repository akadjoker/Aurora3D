/** ****************************************************************************
  Aurora Grass Demo - SDL/OpenGL application.
**************************************************************************** */
#ifndef __GrassApp_H__
#define __GrassApp_H__

#include "Aurora/RenderSystem.h"
#include "Aurora/Mesh.h"
#include "Aurora/Math.h"
#include "Aurora/Batch.h"
#include "Aurora/Platform/PlatformWindow.h"
#include "Camera.h"
#include "CameraMan.h"
#include <vector>

namespace Aurora
{

class GrassApp
{
public:
    GrassApp();
    ~GrassApp();

    bool setup();
    void run();

private:
    void createMaterials();
    void createGrassMesh();
    void createGroundMesh();
    void setupCamera();
    void setupLight();

    Platform::PlatformWindow* mWindow;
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
};

} // namespace Aurora

#endif
