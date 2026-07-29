/** ****************************************************************************
  Aurora Grass Demo implementation.
**************************************************************************** */
#include "GrassApp.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Texture.h"
#include "Aurora/RenderTexture.h"
#include "Aurora/FileSystem.h"
#include "SDLPlatformWindow.h"
#include "Aurora/OpenGL.h"
#include <Aurora/Log.h>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <chrono>

namespace Aurora
{

#pragma pack(push, 1)
struct GrassVertex
{
    float x, y, z;
    float nx, ny, nz;
    float u, v;
};
#pragma pack(pop)

GrassApp::GrassApp()
    : mWindow(nullptr)
    , mRenderSystem(nullptr)
    , mGrassMesh(nullptr)
    , mGroundMesh(nullptr)
    , mGroundSubMesh(nullptr)
    , mGrassMaterial(nullptr)
    , mGroundMaterial(nullptr)
    , mCameraMan(&mCamera)
    , mBatch(nullptr)
    , mTime(0.0f)
    , mLightPhase(0.0f)
{
}

GrassApp::~GrassApp()
{
    // Cleanup order matters: materials reference programs/textures, meshes reference materials
    MaterialManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    TextureManager::getSingleton().removeAll();
    RenderTextureManager::getSingleton().removeAll();
    delete mBatch;
    delete mRenderSystem;
    if (mWindow)
    {
        mWindow->destroy();
        delete mWindow;
    }
}

bool GrassApp::setup()
{
    mWindow = new Platform::SDLPlatformWindow();
    if (!mWindow->create("Aurora Grass - SDL2/OpenGL", 1280, 720, /*debugContext=*/true))
        return false;

    mRenderSystem = new RenderSystem();
    if (!mRenderSystem->initialize(mWindow->getWidth(), mWindow->getHeight(), /*enableGLDebug=*/true))
        return false;

    mRenderSystem->setClearColor(0.05f, 0.05f, 0.1f, 1.0f);

    // Init 2D batch renderer for debug overlays (FPS, etc.)
    mBatch = new BatchRenderer();
    mBatch->Init();
    mBatch->Resize(mWindow->getWidth(), mWindow->getHeight());

    FileSystem::getSingleton().addSearchPath("shaders");

    createMaterials();
    if (!mGrassMaterial || !mGroundMaterial)
    {
        Log::error("Failed to create materials.");
        return false;
    }

    createGrassMesh();
    createGroundMesh();
    setupCamera();
    setupLight();
    return true;
}

void GrassApp::createMaterials()
{
    std::string vs = FileSystem::getSingleton().readText("grass.vert");
    std::string fs = FileSystem::getSingleton().readText("grass.frag");
    if (vs.empty() || fs.empty())
    {
        Log::error("Failed to load grass shaders.");
        return;
    }

    GpuProgramManager::getSingleton().createProgram("grass_vs", vs, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("grass_fs", fs, GpuProgram::FRAGMENT_PROGRAM);

    mGrassMaterial = MaterialManager::getSingleton().create("GrassMaterial");
    Pass* grassPass = mGrassMaterial->createTechnique()->createPass();
    grassPass->setVertexProgram("grass_vs");
    grassPass->setFragmentProgram("grass_fs");
    grassPass->setDepthWrite(false);
    grassPass->setDepthCheck(true);
    grassPass->setCullingMode(CULL_NONE);

    mGroundMaterial = MaterialManager::getSingleton().create("GroundMaterial");
    Pass* groundPass = mGroundMaterial->createTechnique()->createPass();
    groundPass->setVertexProgram("grass_vs");
    groundPass->setFragmentProgram("grass_fs");
    groundPass->setDepthWrite(true);
    groundPass->setDepthCheck(true);
    groundPass->setCullingMode(CULL_ANTICLOCKWISE);
    // Ground is a single plane, no wind animation
    groundPass->getFragmentProgramParameters()->setNamedConstant("uTime", 0.0f);
}

void GrassApp::setupCamera()
{
    mCamera.setPosition(Vec3(0.0f, 80.0f, 200.0f));
    mCamera.lookAt(Vec3(0.0f, 20.0f, 0.0f));
    mCamera.setFOV(45.0f);
    mCamera.setNearClip(0.1f);
    mCamera.setFarClip(2000.0f);
}

void GrassApp::setupLight()
{
    // Light colour animated in the render loop via uniform.
}

void GrassApp::createGrassMesh()
{
    const float GRASS_WIDTH = 40.0f;
    const float GRASS_HEIGHT = 40.0f;

    Mesh* mesh = MeshManager::getSingleton().createManual("grass");
    mGrassMesh = mesh;

    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexStart = 0;
    sm->vertexData->vertexCount = 12;
    sm->indexData->indexCount = 18;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, 0, VET_FLOAT3, VES_POSITION);
    decl->addElement(0, sizeof(float) * 3, VET_FLOAT3, VES_NORMAL);
    decl->addElement(0, sizeof(float) * 6, VET_FLOAT2, VES_TEXTURE_COORDINATES, 0);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0),
                                                        sm->vertexData->vertexCount,
                                                        HBU_STATIC);
    vb->lock();
    GrassVertex* verts = static_cast<GrassVertex*>(vb->getDataPtr());

    for (unsigned int i = 0; i < 3; i++)
    {
        float x = std::cos(degToRad(i * 60.0f)) * GRASS_WIDTH / 2.0f;
        float z = std::sin(degToRad(i * 60.0f)) * GRASS_WIDTH / 2.0f;

        for (unsigned int j = 0; j < 4; j++)
        {
            GrassVertex& vert = verts[i * 4 + j];
            vert.x = (j < 2) ? -x : x;
            vert.y = (j % 2 == 0) ? GRASS_HEIGHT : 0.0f;
            vert.z = (j < 2) ? -z : z;
            vert.nx = 0.0f;
            vert.ny = 1.0f;
            vert.nz = 0.0f;
            vert.u = (j < 2) ? 0.0f : 1.0f;
            vert.v = (j % 2);
        }
    }

    vb->unlock();  // commit + upload
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT,
                                                      sm->indexData->indexCount,
                                                      HBU_STATIC);
    ib->lock();
    uint16_t* indices = static_cast<uint16_t*>(ib->getDataPtr());
    for (unsigned int i = 0; i < 3; i++)
    {
        unsigned int off = i * 4;
        *indices++ = 0 + off;
        *indices++ = 3 + off;
        *indices++ = 1 + off;
        *indices++ = 0 + off;
        *indices++ = 3 + off;
        *indices++ = 1 + off;
    }
    ib->unlock();
    sm->indexData->indexBuffer = ib;

    // Generate a simple grass-colour texture on the fly (not strictly needed for demo).
    // We use a solid green fallback in the fragment shader.

    (void)GRASS_WIDTH;
    (void)GRASS_HEIGHT;

    // Precompute per-instance placement once; recomputing it every frame with
    // rand() made every blade jump to a new random spot each frame.
    const float spacing = 20.0f;
    const float range = 280.0f;
    for (float x = -range; x < range; x += spacing)
    {
        for (float z = -range; z < range; z += spacing)
        {
            float rx = (std::rand() / static_cast<float>(RAND_MAX)) * 14.0f - 7.0f;
            float rz = (std::rand() / static_cast<float>(RAND_MAX)) * 14.0f - 7.0f;
            float scaleY = 0.85f + (std::rand() / static_cast<float>(RAND_MAX)) * 0.3f;

            Mat4 model = Mat4();
            model = Mat4::Translate(x + rx, 0.0f, z + rz) * model;
            model = Mat4::Scale(1.0f, scaleY, 1.0f) * model;
            mGrassInstances.push_back(model);
        }
    }
}

void GrassApp::createGroundMesh()
{
    Mesh* mesh = MeshManager::getSingleton().createManual("ground");
    mGroundMesh = mesh;

    SubMesh* sm = mesh->createSubMesh();
    mGroundSubMesh = sm;
    sm->useSharedVertices = false;
    sm->vertexData->vertexStart = 0;
    sm->vertexData->vertexCount = 4;
    sm->indexData->indexCount = 6;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, 0, VET_FLOAT3, VES_POSITION);
    decl->addElement(0, sizeof(float) * 3, VET_FLOAT3, VES_NORMAL);
    decl->addElement(0, sizeof(float) * 6, VET_FLOAT2, VES_TEXTURE_COORDINATES, 0);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0),
                                                        sm->vertexData->vertexCount,
                                                        HBU_STATIC);
    vb->lock();
    GrassVertex* verts = static_cast<GrassVertex*>(vb->getDataPtr());

    // Large flat plane at Y=0, 1000x1000
    verts[0] = {-500, 0, -500, 0, 1, 0, 0, 0};
    verts[1] = { 500, 0, -500, 0, 1, 0, 1, 0};
    verts[2] = { 500, 0,  500, 0, 1, 0, 1, 1};
    verts[3] = {-500, 0,  500, 0, 1, 0, 0, 1};

    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT,
                                                      sm->indexData->indexCount,
                                                      HBU_STATIC);
    ib->lock();
    uint16_t* indices = static_cast<uint16_t*>(ib->getDataPtr());
    indices[0] = 0;
    indices[1] = 2;
    indices[2] = 1;
    indices[3] = 0;
    indices[4] = 3;
    indices[5] = 2;
    ib->unlock();
    sm->indexData->indexBuffer = ib;
}

void GrassApp::run()
{
    using Clock = std::chrono::steady_clock;
    Clock::time_point last = Clock::now();

    Mesh* grass = MeshManager::getSingleton().getByName("grass");
    if (!grass || grass->getSubMeshes().empty()) return;
    SubMesh* grassSM = grass->getSubMeshes()[0];

    while (mWindow->isOpen())
    {
        Clock::time_point now = Clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        mTime += dt;

        mWindow->pollEvents();

        if (mWindow->isMinimized())
            continue;

        int width = mWindow->getWidth();
        int height = mWindow->getHeight();
        if (height <= 0) continue;

        // Animate light colour
        mLightPhase += dt * 2.0f;
        float lightIntensity = 0.5f + 0.5f * std::sin(mLightPhase);

        // Free camera: hold left mouse button to look around, WASD to move.
        mCameraMan.update(dt, mWindow);

        Mat4 proj = mCamera.getProjectionMatrix(width / static_cast<float>(height));
        Mat4 view = mCamera.getViewMatrix();

        mRenderSystem->setViewport(0, 0, width, height);
        mRenderSystem->setProjection(proj);
        mRenderSystem->setView(view);
        mRenderSystem->setClearColor(0.05f, 0.05f, 0.1f, 1.0f);
        mRenderSystem->clear();

        Pass* grassPass = mGrassMaterial->getBestPass();
        grassPass->getFragmentProgramParameters()->setNamedConstant("uLightDir", 0.3f, -1.0f, 0.5f);
        grassPass->getFragmentProgramParameters()->setNamedConstant("uLightColour", 1.0f, 1.0f, 0.3f * lightIntensity + 0.2f);
        grassPass->getFragmentProgramParameters()->setNamedConstant("uTime", mTime);

        // Draw ground
        mRenderSystem->setModel(Mat4());
        mRenderSystem->renderSubMesh(mGroundSubMesh, mGroundMaterial);

        // Draw the precomputed grass instances, mimicking StaticGeometry
        for (const Mat4& model : mGrassInstances)
        {
            mRenderSystem->setModel(model);
            mRenderSystem->renderSubMesh(grassSM, mGrassMaterial);
        }

        
//        FPS overlay using 2D batch
        {
            static float fpsAccum = 0.0f;
            static int fpsFrames = 0;
            static float fpsDisplay = 0.0f;
            fpsAccum += dt;
            fpsFrames++;
            if (fpsAccum >= 0.5f)
            {
                fpsDisplay = fpsFrames / fpsAccum;
                fpsAccum = 0.0f;
                fpsFrames = 0;
            }

            char fpsText[64];
            snprintf(fpsText, sizeof(fpsText), "FPS: %.1f", fpsDisplay);

            mBatch->BeginFrame();
            mBatch->SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
            mBatch->drawText(10.0f, 10.0f, 16.0f, fpsText);
            mBatch->EndFrame();
        }
        mWindow->swapBuffers();
    }
}

} // namespace Aurora
