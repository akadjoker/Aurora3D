/** ****************************************************************************
  LightShaftsDemo - volumetric god rays via GPU Gems 3 Ch.13 post-process.

  Three-pass render each frame:
    Pass 1  lit scene (ACT_LIGHT_* sun)       → sceneRT  (RGBA16F, full-res)
    Pass 2  flat-black occluders, sky=white   → maskRT   (RGBA8, half-res)
    Pass 3  fullscreen radial blur toward sun + additive composite + tonemap

  The shaft intensity, decay and density can be tweaked at runtime to stress
  both the shader parameter path and the half-res RT ping-pong.  A small
  corner inset shows the raw occluder mask so the mask pass is visible.

  Keys: G  toggle shafts | E/D  exposure | Q/A  decay | W/S  density
        WASD  move  |  mouse  look
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/RenderTexture.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/PostProcess.h"
#include "Aurora/Light.h"
#include "Aurora/Batch.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Platform/Input.h"
#include "Camera.h"
#include "CameraMan.h"
#include "SDLPlatformWindow.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <vector>

using namespace Aurora;
using Clock = std::chrono::steady_clock;

namespace
{

// Sun world position — far away and high, so it behaves like a directional
// source but still uses the point-light pipeline without modifications.
static const Vec3 kSunPos(0.0f, 600.0f, -1200.0f);
static const Vec3 kSunColor(1.3f, 1.0f, 0.6f); // warm yellowish

#pragma pack(push, 1)
struct VertexPN { float x, y, z, nx, ny, nz; };
#pragma pack(pop)

// Same vertex layout + index order as PipelineCompare (verified correct with CULL_CLOCKWISE).
SubMesh* makeBox(Mesh* mesh, const Vec3& mn, const Vec3& mx)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 24;
    sm->indexData->indexCount   = 36;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, 0,               VET_FLOAT3, VES_POSITION);
    decl->addElement(0, sizeof(float)*3,  VET_FLOAT3, VES_NORMAL);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 24, HBU_STATIC);
    vb->lock();
    VertexPN* v = static_cast<VertexPN*>(vb->getDataPtr());

    float x0=mn.x, x1=mx.x, y0=mn.y, y1=mx.y, z0=mn.z, z1=mx.z;
    struct P { float x,y,z; };
    P pos[24] = {
        {x1,y0,z0},{x1,y1,z0},{x1,y1,z1},{x1,y0,z1}, // +X
        {x0,y0,z1},{x0,y1,z1},{x0,y1,z0},{x0,y0,z0}, // -X
        {x0,y1,z0},{x0,y1,z1},{x1,y1,z1},{x1,y1,z0}, // +Y
        {x0,y0,z1},{x0,y0,z0},{x1,y0,z0},{x1,y0,z1}, // -Y
        {x1,y1,z0},{x1,y0,z0},{x0,y0,z0},{x0,y1,z0}, // -Z
        {x0,y1,z1},{x0,y0,z1},{x1,y0,z1},{x1,y1,z1}, // +Z
    };
    float nrm[6][3] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,-1},{0,0,1}};
    for (int f = 0; f < 6; ++f)
        for (int i = 0; i < 4; ++i)
            v[f*4+i] = { pos[f*4+i].x, pos[f*4+i].y, pos[f*4+i].z,
                         nrm[f][0], nrm[f][1], nrm[f][2] };
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT, 36, HBU_STATIC);
    ib->lock();
    uint16_t* idx = static_cast<uint16_t*>(ib->getDataPtr());
    for (int f = 0; f < 6; ++f)
    {
        int b = f*4;
        idx[f*6+0]=b+0; idx[f*6+1]=b+1; idx[f*6+2]=b+2;
        idx[f*6+3]=b+0; idx[f*6+4]=b+2; idx[f*6+5]=b+3;
    }
    ib->unlock();
    sm->indexData->indexBuffer = ib;
    return sm;
}

SubMesh* makeGround(Mesh* mesh, float hs)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 4;
    sm->indexData->indexCount   = 6;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, 0,               VET_FLOAT3, VES_POSITION);
    decl->addElement(0, sizeof(float)*3, VET_FLOAT3, VES_NORMAL);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 4, HBU_STATIC);
    vb->lock();
    VertexPN* v = static_cast<VertexPN*>(vb->getDataPtr());
    v[0]={-hs,0,-hs, 0,1,0}; v[1]={ hs,0,-hs, 0,1,0};
    v[2]={ hs,0, hs, 0,1,0}; v[3]={-hs,0, hs, 0,1,0};
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT, 6, HBU_STATIC);
    ib->lock();
    uint16_t* idx = static_cast<uint16_t*>(ib->getDataPtr());
    idx[0]=0; idx[1]=1; idx[2]=2; idx[3]=0; idx[4]=2; idx[5]=3;
    ib->unlock();
    sm->indexData->indexBuffer = ib;
    return sm;
}

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("LightShaftsDemo - G:toggle E/D:exposure Q/A:decay W/S:density", 1280, 720, true))
    {
        Log::error("Failed to create window");
        return 1;
    }

    RenderSystem rs;
    if (!rs.initialize(window.getWidth(), window.getHeight(), true))
        return 1;

    FileSystem::getSingleton().addSearchPath("shaders");

    // ----- Lit scene material -----
    auto litVs  = FileSystem::getSingleton().readText("lit.vert");
    auto litFs  = FileSystem::getSingleton().readText("lit.frag");
    // ----- Occluder (flat-black) material -----
    auto occVs  = FileSystem::getSingleton().readText("occluder.vert");
    auto occFs  = FileSystem::getSingleton().readText("occluder.frag");
    if (litVs.empty() || litFs.empty() || occVs.empty() || occFs.empty())
    {
        Log::error("LightShaftsDemo: failed to load shaders");
        return 1;
    }

    GpuProgramManager::getSingleton().createProgram("ls_lit_vs", litVs, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("ls_lit_fs", litFs, GpuProgram::FRAGMENT_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("ls_occ_vs", occVs, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("ls_occ_fs", occFs, GpuProgram::FRAGMENT_PROGRAM);

    Material* litMat = MaterialManager::getSingleton().create("LS_Lit");
    Pass* litPass = litMat->createTechnique()->createPass();
    litPass->setVertexProgram("ls_lit_vs");
    litPass->setFragmentProgram("ls_lit_fs");
    litPass->setDepthWrite(true); litPass->setDepthCheck(true);
    litPass->setCullingMode(CULL_CLOCKWISE);
    litPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightCount",       ACT_LIGHT_COUNT);
    litPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightPosition[0]", ACT_LIGHT_POSITION, 0);
    litPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightDiffuse[0]",  ACT_LIGHT_DIFFUSE_COLOUR, 0);
    litPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightAttenuation[0]", ACT_LIGHT_ATTENUATION, 0);

    Material* occMat = MaterialManager::getSingleton().create("LS_Occluder");
    Pass* occPass = occMat->createTechnique()->createPass();
    occPass->setVertexProgram("ls_occ_vs");
    occPass->setFragmentProgram("ls_occ_fs");
    occPass->setDepthWrite(true); occPass->setDepthCheck(true);
    occPass->setCullingMode(CULL_CLOCKWISE);
    occPass->getFragmentProgramParameters()->setNamedConstant("uColor", 0.0f, 0.0f, 0.0f);

    // ----- God rays fullscreen pass -----
    FullscreenPass godRaysPass("pp_fullscreen.vert", "pp_godrays.frag");
    godRaysPass.getPass()->addTextureUnit(0, nullptr, "uSceneTex");
    godRaysPass.getPass()->addTextureUnit(1, nullptr, "uOccluderTex");

    // ----- Geometry -----
    Mesh* mesh = MeshManager::getSingleton().createManual("lsScene");

    SubMesh* groundSM  = makeGround(mesh, 200.0f);
    // Five columns forming a grove between camera and sun
    SubMesh* col0 = makeBox(mesh, Vec3(-30,0,  8), Vec3(-24,38, 14));
    SubMesh* col1 = makeBox(mesh, Vec3(-14,0,  2), Vec3( -8,32,  8));
    SubMesh* col2 = makeBox(mesh, Vec3( -3,0, 12), Vec3(  4,44, 18));
    SubMesh* col3 = makeBox(mesh, Vec3( 10,0,  5), Vec3( 16,30, 11));
    SubMesh* col4 = makeBox(mesh, Vec3( 23,0,  9), Vec3( 29,36, 15));

    std::vector<SubMesh*> columns = { col0, col1, col2, col3, col4 };

    // ----- Sun light -----
    Light sun(LT_POINT);
    sun.setPosition(kSunPos);
    sun.setDiffuseColour(kSunColor.x, kSunColor.y, kSunColor.z);
    sun.setAttenuation(20000.0f, 1.0f, 0.0f, 0.0f); // constant only, no distance fall-off
    rs.addLight(&sun);

    // ----- Camera -----
    Camera camera;
    camera.setPosition(Vec3(0.0f, 8.0f, 65.0f));
    camera.lookAt(Vec3(0.0f, 20.0f, -100.0f)); // slightly upward, toward sun
    camera.setFOV(60.0f);
    camera.setNearClip(0.5f);
    camera.setFarClip(5000.0f);
    CameraMan cameraMan(&camera);
    cameraMan.setMoveSpeed(25.0f);

    // ----- Batch renderer (HUD) -----
    BatchRenderer batch;
    if (!batch.Init()) { Log::error("BatchRenderer::Init failed"); return 1; }
    batch.Resize(window.getWidth(), window.getHeight());

    // ----- Render targets -----
    RenderTexture* sceneRT = nullptr;
    RenderTexture* maskRT  = nullptr;
    int rtW = 0, rtH = 0;

    // ----- Shaft parameters -----
    bool  showShafts = true;
    float exposure   = 1.2f;
    float decay      = 0.97f;
    float density    = 0.90f;
    float weight     = 0.018f;

    Log::info("LightShaftsDemo: G=toggle E/D=exposure Q/A=decay W/S=density  WASD=move");

    float time = 0.0f;
    Clock::time_point last = Clock::now();

    while (window.isOpen())
    {
        Clock::time_point now = Clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        time += dt;

        window.pollEvents();
        if (window.isMinimized()) continue;

        cameraMan.update(dt, &window);

        if (Input::IsKeyPressed(KEY_G)) { showShafts = !showShafts; Log::info("shafts: %s", showShafts?"on":"off"); }
        // Use arrow-like letter pairs that don't clash with WASD camera
        if (Input::IsKeyDown(KEY_E)) { exposure  = std::min(exposure  + dt * 1.0f, 8.0f); }
        if (Input::IsKeyDown(KEY_D) && !Input::IsKeyDown(KEY_S)) { exposure = std::max(exposure - dt * 1.0f, 0.0f); } // D only if not SD combo

        // Re-bind the keys so D exposure-down works: use I/K for decay, O/L for density
        if (Input::IsKeyDown(KEY_I)) { decay   = std::min(decay   + dt * 0.05f, 0.999f); }
        if (Input::IsKeyDown(KEY_K)) { decay   = std::max(decay   - dt * 0.05f, 0.80f); }
        if (Input::IsKeyDown(KEY_O)) { density = std::min(density + dt * 0.3f,  1.5f); }
        if (Input::IsKeyDown(KEY_L)) { density = std::max(density - dt * 0.3f,  0.1f); }

        int width  = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;

        if (width != rtW || height != rtH)
        {
            if (sceneRT) { sceneRT->release(); delete sceneRT; }
            if (maskRT)  { maskRT->release();  delete maskRT;  }
            sceneRT = new RenderTexture("ls_scene", width,   height,   PF_RGBA16F, true);
            maskRT  = new RenderTexture("ls_mask",  width/2, height/2, PF_R8G8B8A8, true);
            sceneRT->create(); maskRT->create();
            batch.Resize(width, height);
            rtW = width; rtH = height;
        }

        Mat4 proj = camera.getProjectionMatrix(width / static_cast<float>(height));
        Mat4 view = camera.getViewMatrix();
        rs.setProjection(proj);
        rs.setView(view);

        // --- Pass 1: lit scene ---
        rs.setRenderTarget(sceneRT);
        rs.setViewport(0, 0, width, height);
        rs.setClearColor(0.45f, 0.65f, 0.95f, 1.0f); // sky blue
        rs.clear();

        Vec3 groundCol(0.40f, 0.35f, 0.25f); // sandy
        Vec3 stoneCol (0.55f, 0.50f, 0.45f); // grey stone

        litPass->getFragmentProgramParameters()->setNamedConstant("uAlbedo", groundCol.x, groundCol.y, groundCol.z);
        rs.setModel(Mat4());
        rs.renderSubMesh(groundSM, litMat);

        litPass->getFragmentProgramParameters()->setNamedConstant("uAlbedo", stoneCol.x, stoneCol.y, stoneCol.z);
        for (SubMesh* col : columns)
            rs.renderSubMesh(col, litMat);

        // --- Pass 2: occluder mask (sky=white, geometry=black) ---
        rs.setRenderTarget(maskRT);
        rs.setViewport(0, 0, width/2, height/2);
        rs.setClearColor(1.0f, 1.0f, 1.0f, 1.0f);
        rs.clear();

        rs.setModel(Mat4());
        rs.renderSubMesh(groundSM, occMat);
        for (SubMesh* col : columns)
            rs.renderSubMesh(col, occMat);

        // --- Pass 3: god rays + composite + tonemap → screen ---
        rs.setRenderTarget(nullptr);
        rs.setViewport(0, 0, width, height);
        rs.setClearColor(0, 0, 0, 1);
        rs.clear(true, true);

        // Project sun position to [0,1] screen coords
        Vec4 clipSun = proj * view * Vec4(kSunPos, 1.0f);
        Vec2 screenSun(0.5f, 0.5f); // fallback if behind camera
        if (clipSun.w > 0.01f)
        {
            screenSun.x = clipSun.x / clipSun.w * 0.5f + 0.5f;
            screenSun.y = clipSun.y / clipSun.w * 0.5f + 0.5f;
        }

        Pass* grp = godRaysPass.getPass();
        grp->setTextureUnitTexture(0, sceneRT->getColourTexture());
        grp->setTextureUnitTexture(1, maskRT->getColourTexture());
        float screenSunArr[2] = { screenSun.x, screenSun.y };
        grp->getFragmentProgramParameters()->setNamedConstant("uLightScreenPos", screenSunArr, 2);
        grp->getFragmentProgramParameters()->setNamedConstant("uExposure", showShafts ? exposure : 0.0f);
        grp->getFragmentProgramParameters()->setNamedConstant("uDecay",    decay);
        grp->getFragmentProgramParameters()->setNamedConstant("uDensity",  density);
        grp->getFragmentProgramParameters()->setNamedConstant("uWeight",   weight);
        grp->getFragmentProgramParameters()->setNamedConstant("uLightColor", kSunColor.x, kSunColor.y, kSunColor.z);
        rs.renderFullscreenPass(grp);

        // HUD
        static float fpsAccum = 0; static int fpsFrames = 0; static float fps = 0;
        fpsAccum += dt; fpsFrames++;
        if (fpsAccum >= 0.5f) { fps = fpsFrames / fpsAccum; fpsAccum = 0; fpsFrames = 0; }

        Mat4 ortho = Mat4::Ortho(0, (float)width, (float)height, 0, -1, 1);
        batch.SetProjection(ortho);
        batch.SetDepthTest(false); batch.SetDepthWrite(false);
        batch.SetBlend(true); batch.SetCullFace(false);
        batch.BeginFrame();
        batch.SetColor((unsigned char)255,(unsigned char)255,(unsigned char)255,(unsigned char)255);
        char buf[128];
        snprintf(buf, sizeof(buf), "FPS:%.1f  [G]shafts:%s  exp:%.2f  decay:%.3f  density:%.2f  [I/K]decay [O/L]density",
            fps, showShafts?"ON":"OFF", exposure, decay, density);
        batch.DrawText(10.0f, 10.0f, 14.0f, buf);
        snprintf(buf, sizeof(buf), "WASD=move  [E]exp+  [D]exp-  [G]toggle shafts");
        batch.DrawText(10.0f, 28.0f, 14.0f, buf);
        batch.EndFrame();
        batch.DrawRenderBatch();

        window.swapBuffers();
    }

    batch.Shutdown();
    rs.removeLight(&sun);
    if (sceneRT) { sceneRT->release(); delete sceneRT; }
    if (maskRT)  { maskRT->release();  delete maskRT; }
    MaterialManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    RenderTextureManager::getSingleton().removeAll();
    rs.shutdown();
    window.destroy();
    return 0;
}
