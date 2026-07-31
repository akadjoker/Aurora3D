/** ****************************************************************************
  ManyLightsDemo - stresses the *real* Aurora::Light / RenderSystem::addLight
  path (ACT_LIGHT_* auto-constants), which no other demo actually exercises
  yet (Grass fakes a single light via hand-set uniforms). 8 orbiting point
  lights (AURORA_MAX_LIGHTS) over a grid of boxes; same HDR + toggleable
  post-process chain as the Grass demo (keys 1/2/3/4).

  No scene graph here: AURORA_MAX_LIGHTS=8 is a ForwardPipeline limitation
  (a shader can only declare a fixed-size uniform array) - a SceneManager
  would later pick which 8 lights matter per-object instead of just taking
  the first 8 registered. A DeferredPipeline sidesteps the cap entirely
  (one pass per light over the G-buffer, no shader-side array at all).
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/RenderTexture.h"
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

#pragma pack(push, 1)
struct LitVertex
{
    float x, y, z;
    float nx, ny, nz;
};
#pragma pack(pop)

const int MAX_LIGHTS = 8;

Vec3 rainbow(float hue01)
{
    return Vec3(
        0.5f + 0.5f * cosf(TwoPi * (hue01 + 0.0f)),
        0.5f + 0.5f * cosf(TwoPi * (hue01 + 0.3333f)),
        0.5f + 0.5f * cosf(TwoPi * (hue01 + 0.6667f)));
}

// Same box vertex arrangement/winding as PortalOcclusion's makeBox (already
// proven correct with CULL_CLOCKWISE there), with a real per-face normal
// added so it can actually be lit.
SubMesh* makeBox(Mesh* mesh, const Vec3& minCorner, const Vec3& maxCorner)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 24;
    sm->indexData->indexCount = 36;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, 0, VET_FLOAT3, VES_POSITION);
    decl->addElement(0, sizeof(float) * 3, VET_FLOAT3, VES_NORMAL);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 24, HBU_STATIC);
    vb->lock();
    LitVertex* v = static_cast<LitVertex*>(vb->getDataPtr());

    float x0 = minCorner.x, x1 = maxCorner.x;
    float y0 = minCorner.y, y1 = maxCorner.y;
    float z0 = minCorner.z, z1 = maxCorner.z;

    struct P { float x, y, z; };
    P pos[24] = {
        {x1,y0,z0},{x1,y0,z1},{x1,y1,z1},{x1,y1,z0}, // +X
        {x0,y0,z0},{x0,y1,z0},{x0,y1,z1},{x0,y0,z1}, // -X
        {x0,y1,z0},{x1,y1,z0},{x1,y1,z1},{x0,y1,z1}, // +Y
        {x0,y0,z0},{x0,y0,z1},{x1,y0,z1},{x1,y0,z0}, // -Y
        {x1,y0,z0},{x1,y1,z0},{x0,y1,z0},{x0,y0,z0}, // -Z
        {x0,y0,z1},{x0,y1,z1},{x1,y1,z1},{x1,y0,z1}, // +Z
    };
    float nrm[6][3] = {
        { 1, 0, 0}, {-1, 0, 0},
        { 0, 1, 0}, { 0,-1, 0},
        { 0, 0,-1}, { 0, 0, 1},
    };
    for (int face = 0; face < 6; ++face)
    {
        for (int i = 0; i < 4; ++i)
        {
            LitVertex& vert = v[face * 4 + i];
            vert.x = pos[face * 4 + i].x;
            vert.y = pos[face * 4 + i].y;
            vert.z = pos[face * 4 + i].z;
            vert.nx = nrm[face][0];
            vert.ny = nrm[face][1];
            vert.nz = nrm[face][2];
        }
    }
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT, 36, HBU_STATIC);
    ib->lock();
    uint16_t* idx = static_cast<uint16_t*>(ib->getDataPtr());
    for (int face = 0; face < 6; ++face)
    {
        int base = face * 4;
        idx[face * 6 + 0] = base + 0; idx[face * 6 + 1] = base + 2; idx[face * 6 + 2] = base + 1;
        idx[face * 6 + 3] = base + 0; idx[face * 6 + 4] = base + 3; idx[face * 6 + 5] = base + 2;
    }
    ib->unlock();
    sm->indexData->indexBuffer = ib;

    return sm;
}

SubMesh* makeGroundPlane(Mesh* mesh, float halfSize)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 4;
    sm->indexData->indexCount = 6;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, 0, VET_FLOAT3, VES_POSITION);
    decl->addElement(0, sizeof(float) * 3, VET_FLOAT3, VES_NORMAL);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 4, HBU_STATIC);
    vb->lock();
    LitVertex* v = static_cast<LitVertex*>(vb->getDataPtr());
    v[0] = {-halfSize, 0, -halfSize, 0, 1, 0};
    v[1] = { halfSize, 0, -halfSize, 0, 1, 0};
    v[2] = { halfSize, 0,  halfSize, 0, 1, 0};
    v[3] = {-halfSize, 0,  halfSize, 0, 1, 0};
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT, 6, HBU_STATIC);
    ib->lock();
    uint16_t* idx = static_cast<uint16_t*>(ib->getDataPtr());
    idx[0] = 0; idx[1] = 2; idx[2] = 1;
    idx[3] = 0; idx[4] = 3; idx[5] = 2;
    ib->unlock();
    sm->indexData->indexBuffer = ib;

    return sm;
}

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("ManyLightsDemo - 8 real Aurora::Light sources", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }

    RenderSystem renderSystem;
    if (!renderSystem.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;
    renderSystem.setClearColor(0.02f, 0.02f, 0.04f, 1.0f);

    FileSystem::getSingleton().addSearchPath("shaders");

    std::string vs = FileSystem::getSingleton().readText("lit.vert");
    std::string fs = FileSystem::getSingleton().readText("lit.frag");
    if (vs.empty() || fs.empty())
    {
        Log::error("Failed to load lit.vert/lit.frag");
        return 1;
    }
    GpuProgramManager::getSingleton().createProgram("lit_vs", vs, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("lit_fs", fs, GpuProgram::FRAGMENT_PROGRAM);

    Material* litMat = MaterialManager::getSingleton().create("Lit");
    Pass* litPass = litMat->createTechnique()->createPass();
    litPass->setVertexProgram("lit_vs");
    litPass->setFragmentProgram("lit_fs");
    litPass->setDepthWrite(true);
    litPass->setDepthCheck(true);
    litPass->setCullingMode(CULL_CLOCKWISE);
    litPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightCount", ACT_LIGHT_COUNT);
    for (int i = 0; i < MAX_LIGHTS; ++i)
    {
        char name[32];
        snprintf(name, sizeof(name), "uLightPosition[%d]", i);
        litPass->getFragmentProgramParameters()->setNamedAutoConstant(name, ACT_LIGHT_POSITION, i);
        snprintf(name, sizeof(name), "uLightDiffuse[%d]", i);
        litPass->getFragmentProgramParameters()->setNamedAutoConstant(name, ACT_LIGHT_DIFFUSE_COLOUR, i);
        snprintf(name, sizeof(name), "uLightAttenuation[%d]", i);
        litPass->getFragmentProgramParameters()->setNamedAutoConstant(name, ACT_LIGHT_ATTENUATION, i);
    }

    Mesh* mesh = MeshManager::getSingleton().createManual("manyLightsScene");
    SubMesh* groundSM = makeGroundPlane(mesh, 220.0f);
    SubMesh* boxSM = makeBox(mesh, Vec3(-8.0f, 0.0f, -8.0f), Vec3(8.0f, 20.0f, 8.0f));

    // Grid of boxes to catch the light - not a scene graph, just a flat
    // array of world matrices + per-box colour, drawn each frame.
    struct BoxInstance { Mat4 model; Vec3 colour; };
    std::vector<BoxInstance> boxes;
    const int gridN = 7;
    const float gridSpacing = 32.0f;
    for (int gx = -gridN; gx <= gridN; ++gx)
    {
        for (int gz = -gridN; gz <= gridN; ++gz)
        {
            BoxInstance b;
            b.model = Mat4::Translate(gx * gridSpacing, 0.0f, gz * gridSpacing);
            float hue = (gx + gridN) / static_cast<float>(2 * gridN) + (gz + gridN) / static_cast<float>(2 * gridN) * 0.5f;
            b.colour = rainbow(hue) * 0.6f + Vec3(0.15f);
            boxes.push_back(b);
        }
    }

    // 8 orbiting point lights, one per rainbow hue - registered once,
    // repositioned every frame via Light::setPosition.
    std::vector<Light*> lights;
    for (int i = 0; i < MAX_LIGHTS; ++i)
    {
        Light* light = new Light(LT_POINT);
        Vec3 c = rainbow(i / static_cast<float>(MAX_LIGHTS));
        light->setDiffuseColour(c.x, c.y, c.z);
        light->setAttenuation(/*range*/500.0f, /*constant*/1.0f, /*linear*/0.006f, /*quadratic*/0.0009f);
        lights.push_back(light);
        renderSystem.addLight(light);
    }

    Camera camera;
    camera.setPosition(Vec3(0.0f, 170.0f, 260.0f));
    camera.lookAt(Vec3(0.0f, 20.0f, 0.0f));
    camera.setFOV(50.0f);
    camera.setNearClip(0.1f);
    camera.setFarClip(3000.0f);
    CameraMan cameraMan(&camera);
    cameraMan.setMoveSpeed(80.0f);

    BatchRenderer batch;
    if (!batch.Init())
    {
        Log::error("BatchRenderer::Init failed");
        return 1;
    }
    batch.Resize(window.getWidth(), window.getHeight());

    // HDR scene target + toggleable post-process chain, same as Grass.
    RenderTexture* sceneRT = nullptr;
    int sceneRTWidth = 0, sceneRTHeight = 0;
    PostProcessChain postProcess;
    postProcess.addEffect(new SSAOEffect());
    postProcess.addEffect(new BloomEffect());
    postProcess.addEffect(new ToneMapEffect());
    postProcess.addEffect(new FXAAEffect());

    Log::info("ManyLightsDemo: %d lights, %zu boxes. Post-process: 1=SSAO 2=Bloom 3=FXAA 4=ToneMap", MAX_LIGHTS, boxes.size());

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

        if (Input::IsKeyPressed(KEY_ONE))
        {
            PostProcessEffect* fx = postProcess.getEffect("SSAO");
            if (fx) { fx->setEnabled(!fx->isEnabled()); Log::info("SSAO: %s", fx->isEnabled() ? "on" : "off"); }
        }
        if (Input::IsKeyPressed(KEY_TWO))
        {
            PostProcessEffect* fx = postProcess.getEffect("Bloom");
            if (fx) { fx->setEnabled(!fx->isEnabled()); Log::info("Bloom: %s", fx->isEnabled() ? "on" : "off"); }
        }
        if (Input::IsKeyPressed(KEY_THREE))
        {
            PostProcessEffect* fx = postProcess.getEffect("FXAA");
            if (fx) { fx->setEnabled(!fx->isEnabled()); Log::info("FXAA: %s", fx->isEnabled() ? "on" : "off"); }
        }
        if (Input::IsKeyPressed(KEY_FOUR))
        {
            PostProcessEffect* fx = postProcess.getEffect("ToneMap");
            if (fx) { fx->setEnabled(!fx->isEnabled()); Log::info("ToneMap: %s", fx->isEnabled() ? "on" : "off"); }
        }

        int width = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;

        if (width != sceneRTWidth || height != sceneRTHeight)
        {
            if (sceneRT) { sceneRT->release(); delete sceneRT; }
            sceneRT = new RenderTexture("manylights_hdr", width, height, PF_RGBA16F, /*depthBuffer=*/true);
            sceneRT->create();
            postProcess.resize(width, height);
            sceneRTWidth = width;
            sceneRTHeight = height;
        }

        // Orbit each light around the grid at its own radius/height/speed.
        for (int i = 0; i < MAX_LIGHTS; ++i)
        {
            float phase = time * (0.3f + 0.05f * i) + i * (TwoPi / MAX_LIGHTS);
            float radius = 140.0f + 30.0f * (i % 3);
            float height2 = 70.0f + 25.0f * std::sin(time * 0.5f + i);
            lights[i]->setPosition(Vec3(std::cos(phase) * radius, height2, std::sin(phase) * radius));
        }

        renderSystem.setRenderTarget(sceneRT);
        renderSystem.setViewport(0, 0, width, height);
        renderSystem.setProjection(camera.getProjectionMatrix(width / static_cast<float>(height)));
        renderSystem.setView(camera.getViewMatrix());
        renderSystem.setClearColor(0.02f, 0.02f, 0.04f, 1.0f);
        renderSystem.clear();

        litPass->getFragmentProgramParameters()->setNamedConstant("uAlbedo", 0.5f, 0.5f, 0.55f);
        renderSystem.setModel(Mat4());
        renderSystem.renderSubMesh(groundSM, litMat);

        for (const BoxInstance& b : boxes)
        {
            litPass->getFragmentProgramParameters()->setNamedConstant("uAlbedo", b.colour.x, b.colour.y, b.colour.z);
            renderSystem.setModel(b.model);
            renderSystem.renderSubMesh(boxSM, litMat);
        }

        postProcess.render(renderSystem, sceneRT->getColourTexture(), sceneRT->getDepthTexture(), width, height);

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

        Mat4 ortho = Mat4::Ortho(0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, -1.0f, 1.0f);
        batch.SetProjection(ortho);
        batch.SetDepthTest(false);
        batch.SetDepthWrite(false);
        batch.SetBlend(true);
        batch.SetCullFace(false);
        batch.BeginFrame();
        batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
        char line1[96];
        snprintf(line1, sizeof(line1), "FPS: %.1f", fpsDisplay);
        batch.DrawText(10.0f, 10.0f, 16.0f, line1);
        char line2[96];
        snprintf(line2, sizeof(line2), "Lights: %d  Boxes: %zu  [1]SSAO [2]Bloom [3]FXAA [4]ToneMap", MAX_LIGHTS, boxes.size());
        batch.DrawText(10.0f, 30.0f, 16.0f, line2);
        batch.EndFrame();
        batch.DrawRenderBatch();

        window.swapBuffers();
    }

    batch.Shutdown();
    if (sceneRT) { sceneRT->release(); delete sceneRT; }
    for (Light* l : lights) delete l;
    MaterialManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    RenderTextureManager::getSingleton().removeAll();
    renderSystem.shutdown();
    window.destroy();
    return 0;
}
