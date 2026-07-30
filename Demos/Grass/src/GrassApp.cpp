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
#include "Aurora/Platform/Input.h"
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
    , mWindowTarget(nullptr)
    , mViewport(nullptr)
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
    , mSceneRT(nullptr)
    , mPostProcess(nullptr)
    , mSceneRTWidth(0)
    , mSceneRTHeight(0)
{
}

void GrassApp::release()
{
    delete mPostProcess;
    if (mSceneRT) { mSceneRT->release(); delete mSceneRT; }
    MaterialManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    TextureManager::getSingleton().removeAll();
    RenderTextureManager::getSingleton().removeAll();
    delete mBatch;
    delete mRenderSystem;
    delete mWindowTarget; // also deletes the Viewport it owns
    if (mWindow)
    {
        mWindow->destroy();
        delete mWindow;
    }
}

GrassApp::~GrassApp()
{
    // Cleanup order matters: materials reference programs/textures, meshes reference materials
   
}

bool GrassApp::setup()
{
    mWindow = new Platform::SDLPlatformWindow();
    if (!mWindow->create("Aurora Grass - SDL2/OpenGL", 1280, 720, /*debugContext=*/true))
        return false;

    mWindowTarget = new Platform::WindowRenderTarget(mWindow);
    mViewport = mWindowTarget->addViewport(); // full-screen (0,0,1,1)

    mRenderSystem = new RenderSystem();
    if (!mRenderSystem->initialize(mWindow->getWidth(), mWindow->getHeight(), /*enableGLDebug=*/true))
        return false;

    mRenderSystem->setClearColor(0.05f, 0.05f, 0.1f, 1.0f);

    // Init 2D batch renderer for debug overlays (FPS, etc.)
    mBatch = new BatchRenderer();
    mBatch->Init();
    mBatch->Resize(mWindow->getWidth(), mWindow->getHeight());

    FileSystem::getSingleton().addSearchPath("shaders");
    FileSystem::getSingleton().addSearchPath("textures");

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
    setupPostProcess();
    return true;
}

void GrassApp::setupPostProcess()
{
    mPostProcess = new PostProcessChain();
    mPostProcess->addEffect(new SSAOEffect());
    mPostProcess->addEffect(new BloomEffect());
    mPostProcess->addEffect(new ToneMapEffect());
    mPostProcess->addEffect(new FXAAEffect());

    resizeSceneTargets(mWindow->getWidth(), mWindow->getHeight());

    Log::info("Post-process: 1=SSAO 2=Bloom 3=FXAA 4=ToneMap (toggle)");
}

void GrassApp::resizeSceneTargets(int width, int height)
{
    if (width <= 0 || height <= 0) return;
    if (width == mSceneRTWidth && height == mSceneRTHeight) return;

    if (mSceneRT) { mSceneRT->release(); delete mSceneRT; }
    mSceneRT = new RenderTexture("scene_hdr", width, height, PF_RGBA16F, /*depthBuffer=*/true);
    mSceneRT->create();

    mPostProcess->resize(width, height);

    mSceneRTWidth = width;
    mSceneRTHeight = height;
}

void GrassApp::handlePostProcessToggleKeys()
{
    if (Input::IsKeyPressed(KEY_ONE))
    {
        PostProcessEffect* fx = mPostProcess->getEffect("SSAO");
        if (fx) { fx->setEnabled(!fx->isEnabled()); Log::info("SSAO: %s", fx->isEnabled() ? "on" : "off"); }
    }
    if (Input::IsKeyPressed(KEY_TWO))
    {
        PostProcessEffect* fx = mPostProcess->getEffect("Bloom");
        if (fx) { fx->setEnabled(!fx->isEnabled()); Log::info("Bloom: %s", fx->isEnabled() ? "on" : "off"); }
    }
    if (Input::IsKeyPressed(KEY_THREE))
    {
        PostProcessEffect* fx = mPostProcess->getEffect("FXAA");
        if (fx) { fx->setEnabled(!fx->isEnabled()); Log::info("FXAA: %s", fx->isEnabled() ? "on" : "off"); }
    }
    if (Input::IsKeyPressed(KEY_FOUR))
    {
        PostProcessEffect* fx = mPostProcess->getEffect("ToneMap");
        if (fx) { fx->setEnabled(!fx->isEnabled()); Log::info("ToneMap: %s", fx->isEnabled() ? "on" : "off"); }
    }
}

void GrassApp::createMaterials()
{
    std::string vs = FileSystem::getSingleton().readText("grass.vert");
    std::string grassFs = FileSystem::getSingleton().readText("grass.frag");
    std::string groundVs = FileSystem::getSingleton().readText("ground.vert");
    std::string groundFs = FileSystem::getSingleton().readText("ground.frag");
    if (vs.empty() || grassFs.empty() || groundVs.empty() || groundFs.empty())
    {
        Log::error("Failed to load grass/ground shaders.");
        return;
    }

    GpuProgramManager::getSingleton().createProgram("grass_vs", vs, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("grass_fs", grassFs, GpuProgram::FRAGMENT_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("ground_vs", groundVs, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("ground_fs", groundFs, GpuProgram::FRAGMENT_PROGRAM);

    // gras_02.png is a blade sprite with an alpha-cutout silhouette (Ogre's
    // Examples/GrassBlades texture); grass_1024.jpg tiles across the ground.
    Texture* grassTex = TextureManager::getSingleton().createManual("grass_blade");
    grassTex->setFilter(TFO_TRILINEAR);
    grassTex->setAddressMode(TAM_CLAMP);
    grassTex->loadFromFile("gras_02.png");

    Texture* groundTex = TextureManager::getSingleton().createManual("grass_ground");
    groundTex->setFilter(TFO_TRILINEAR);
    groundTex->setAddressMode(TAM_WRAP);
    groundTex->loadFromFile("grass_1024.jpg");

    mGrassMaterial = MaterialManager::getSingleton().create("GrassMaterial");
    Pass* grassPass = mGrassMaterial->createTechnique()->createPass();
    grassPass->setVertexProgram("grass_vs");
    grassPass->setFragmentProgram("grass_fs");
    grassPass->addTextureUnit(0, grassTex, "uDiffuseMap");
    // Alpha-tested (discard), not blended, so the remaining opaque texels
    // still want normal depth writes for correct sorting between blades.
    grassPass->setDepthWrite(true);
    grassPass->setDepthCheck(true);
    grassPass->setCullingMode(CULL_NONE);

    mGroundMaterial = MaterialManager::getSingleton().create("GroundMaterial");
    Pass* groundPass = mGroundMaterial->createTechnique()->createPass();
    groundPass->setVertexProgram("ground_vs");
    groundPass->setFragmentProgram("ground_fs");
    groundPass->addTextureUnit(0, groundTex, "uDiffuseMap");
    groundPass->setDepthWrite(true);
    groundPass->setDepthCheck(true);
    groundPass->setCullingMode(CULL_CLOCKWISE);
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
        *indices++ = 2 + off;
        *indices++ = 3 + off;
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

    // Large flat plane at Y=0, 1000x1000. UVs tile the ground texture
    // several times across it (address mode is TAM_WRAP) instead of
    // stretching one texel over the whole field.
    const float uvTile = 25.0f;
    verts[0] = {-500, 0, -500, 0, 1, 0, 0.0f, 0.0f};
    verts[1] = { 500, 0, -500, 0, 1, 0, uvTile, 0.0f};
    verts[2] = { 500, 0,  500, 0, 1, 0, uvTile, uvTile};
    verts[3] = {-500, 0,  500, 0, 1, 0, 0.0f, uvTile};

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

        mWindowTarget->update(); // cheap: only touches width/height if it actually resized
        int width = mWindowTarget->getWidth();
        int height = mWindowTarget->getHeight();
        if (height <= 0) continue;

        resizeSceneTargets(width, height);
        handlePostProcessToggleKeys();

        // Animate light colour
        mLightPhase += dt * 2.0f;
        float lightIntensity = 0.5f + 0.5f * std::sin(mLightPhase);

        // Free camera: hold left mouse button to look around, WASD to move.
        mCameraMan.update(dt, mWindow);

        Mat4 proj = mCamera.getProjectionMatrix(width / static_cast<float>(height));
        Mat4 view = mCamera.getViewMatrix();

        // Opaque scene renders into the HDR target; the post-process chain
        // below tonemaps/composites it onto the actual window backbuffer.
        mRenderSystem->setRenderTarget(mSceneRT);
        mRenderSystem->setViewport(0, 0, width, height);
        mRenderSystem->setProjection(proj);
        mRenderSystem->setView(view);
        mRenderSystem->setClearColor(0.05f, 0.05f, 0.1f, 1.0f);
        mRenderSystem->clear();

        Vec3 lightDir(0.3f, -1.0f, 0.5f);
        Vec3 lightColour(1.0f, 1.0f, 0.3f * lightIntensity + 0.2f);

        Pass* grassPass = mGrassMaterial->getBestPass();
        grassPass->getFragmentProgramParameters()->setNamedConstant("uLightDir", lightDir.x, lightDir.y, lightDir.z);
        grassPass->getFragmentProgramParameters()->setNamedConstant("uLightColour", lightColour.x, lightColour.y, lightColour.z);
        grassPass->getFragmentProgramParameters()->setNamedConstant("uTime", mTime);

        Pass* groundPass = mGroundMaterial->getBestPass();
        groundPass->getFragmentProgramParameters()->setNamedConstant("uLightDir", lightDir.x, lightDir.y, lightDir.z);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uLightColour", lightColour.x, lightColour.y, lightColour.z);

        // Draw ground
        mRenderSystem->setModel(Mat4());
        mRenderSystem->renderSubMesh(mGroundSubMesh, mGroundMaterial);

        // Draw the precomputed grass instances, mimicking StaticGeometry
        for (const Mat4& model : mGrassInstances)
        {
            mRenderSystem->setModel(model);
            mRenderSystem->renderSubMesh(grassSM, mGrassMaterial);
        }

        // SSAO -> Bloom -> ToneMap -> FXAA, then present to the backbuffer.
        mPostProcess->render(*mRenderSystem, mSceneRT->getColourTexture(), mSceneRT->getDepthTexture(), width, height);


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
            mBatch->DrawText(10.0f, 10.0f, 16.0f, fpsText);
            mBatch->EndFrame();
        }
        mWindow->swapBuffers();
    }
}

} // namespace Aurora
