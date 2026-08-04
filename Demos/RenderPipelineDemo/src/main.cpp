/** ****************************************************************************
  RenderPipelineDemo - validates the pipeline-aware material contract.
  One Material owns a Forward technique and a G-buffer technique. Press T
  to render the same queue through ForwardPipeline or DeferredPipeline.
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/RenderPipeline.h"
#include "Aurora/RenderQueue.h"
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
#include <algorithm>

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

const int kInitialLights = 6;

Vec3 rainbow(float hue01)
{
    return Vec3(
        0.5f + 0.5f * cosf(TwoPi * (hue01 + 0.0f)),
        0.5f + 0.5f * cosf(TwoPi * (hue01 + 0.3333f)),
        0.5f + 0.5f * cosf(TwoPi * (hue01 + 0.6667f)));
}

// Same arrangement as ManyLights' makeBox: one real normal per face.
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
        {x1,y0,z0},{x1,y1,z0},{x1,y1,z1},{x1,y0,z1}, // +X
        {x0,y0,z1},{x0,y1,z1},{x0,y1,z0},{x0,y0,z0}, // -X
        {x0,y1,z0},{x0,y1,z1},{x1,y1,z1},{x1,y1,z0}, // +Y
        {x0,y0,z1},{x0,y0,z0},{x1,y0,z0},{x1,y0,z1}, // -Y
        {x1,y1,z0},{x1,y0,z0},{x0,y0,z0},{x0,y1,z0}, // -Z
        {x0,y1,z1},{x0,y0,z1},{x1,y0,z1},{x1,y1,z1}, // +Z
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
        // Each face's 4 verts are listed counter-clockwise as seen from
        // OUTSIDE, so the two triangles must keep that order (0,1,2)/(0,2,3).
        // Reversing them (0,2,1)/(0,3,2) points every geometric normal inward,
        // which makes CULL_CLOCKWISE cull the outside of the box and show its
        // interior instead.
        idx[face * 6 + 0] = base + 0; idx[face * 6 + 1] = base + 1; idx[face * 6 + 2] = base + 2;
        idx[face * 6 + 3] = base + 0; idx[face * 6 + 4] = base + 2; idx[face * 6 + 5] = base + 3;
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
    if (!window.create("Aurora RenderPipelineDemo - T: Forward / Deferred", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }

    RenderSystem renderSystem;
    if (!renderSystem.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;

#ifndef AURORA_RENDER_DEMO_ASSET_DIR
#define AURORA_RENDER_DEMO_ASSET_DIR "Demos/RenderPipelineDemo"
#endif
    FileSystem::getSingleton().addSearchPath(std::string(AURORA_RENDER_DEMO_ASSET_DIR) + "/shaders");

    // ----- Forward material (lit.vert/frag - ACT_LIGHT_* uniform arrays, capped at AURORA_MAX_LIGHTS) -----
    std::string litVs = FileSystem::getSingleton().readText("lit.vert");
    std::string litFs = FileSystem::getSingleton().readText("lit.frag");
    // ----- Deferred G-buffer material (gbuffer.vert/frag - writes albedo+normal, no light uniforms at all) -----
    std::string gbufVs = FileSystem::getSingleton().readText("gbuffer.vert");
    std::string gbufFs = FileSystem::getSingleton().readText("gbuffer.frag");
    if (litVs.empty() || litFs.empty() || gbufVs.empty() || gbufFs.empty())
    {
        Log::error("Failed to load shaders");
        return 1;
    }

    GpuProgramManager::getSingleton().createProgram("lit_vs", litVs, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("lit_fs", litFs, GpuProgram::FRAGMENT_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("gbuf_vs", gbufVs, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("gbuf_fs", gbufFs, GpuProgram::FRAGMENT_PROGRAM);

    Material* pipelineMaterial = MaterialManager::getSingleton().create("PipelineMaterial");
    Pass* forwardPass = pipelineMaterial->createTechnique(
        Technique::SCHEME_FORWARD, "Forward")->createPass();
    forwardPass->setVertexProgram("lit_vs");
    forwardPass->setFragmentProgram("lit_fs");
    forwardPass->setDepthWrite(true);
    forwardPass->setDepthCheck(true);
    forwardPass->setCullingMode(CULL_CLOCKWISE);
    forwardPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightCount", ACT_LIGHT_COUNT);
    for (int i = 0; i < 8; ++i)
    {
        char name[32];
        snprintf(name, sizeof(name), "uLightPosition[%d]", i);
        forwardPass->getFragmentProgramParameters()->setNamedAutoConstant(name, ACT_LIGHT_POSITION, i);
        snprintf(name, sizeof(name), "uLightDiffuse[%d]", i);
        forwardPass->getFragmentProgramParameters()->setNamedAutoConstant(name, ACT_LIGHT_DIFFUSE_COLOUR, i);
        snprintf(name, sizeof(name), "uLightAttenuation[%d]", i);
        forwardPass->getFragmentProgramParameters()->setNamedAutoConstant(name, ACT_LIGHT_ATTENUATION, i);
    }

    Pass* gbufferPass = pipelineMaterial->createTechnique(
        Technique::SCHEME_GBUFFER, "GBuffer")->createPass();
    gbufferPass->setVertexProgram("gbuf_vs");
    gbufferPass->setFragmentProgram("gbuf_fs");
    gbufferPass->setDepthWrite(true);
    gbufferPass->setDepthCheck(true);
    gbufferPass->setCullingMode(CULL_CLOCKWISE);
    forwardPass->getFragmentProgramParameters()->setNamedConstant("uAlbedo", 0.52f, 0.58f, 0.68f);
    gbufferPass->getFragmentProgramParameters()->setNamedConstant("uAlbedo", 0.52f, 0.58f, 0.68f);

    Mesh* mesh = new Mesh("renderPipelineScene");
    SubMesh* groundSM = makeGroundPlane(mesh, 220.0f);
    SubMesh* boxSM = makeBox(mesh, Vec3(-8.0f, 0.0f, -8.0f), Vec3(8.0f, 20.0f, 8.0f));


    struct BoxInstance { Mat4 model; Vec3 colour; };
    std::vector<BoxInstance> boxes;
    const int gridN = 4;
    const float gridSpacing = 24.0f;
    bool debugSingleBox = false;
    if (debugSingleBox)
    {
        BoxInstance b;
        b.model = Mat4::Translate(0.0f, 0.0f, 0.0f);
        b.colour = Vec3(0.8f, 0.2f, 0.2f);
        boxes.push_back(b);
    }
    else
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

    std::vector<Light*> lights;
    auto spawnLight = [&](int index, int total) {
        Light* light = new Light(LT_POINT);
        Vec3 c = rainbow(index / static_cast<float>(total));
        light->setDiffuseColour(c.x, c.y, c.z);
        light->setAttenuation(/*range*/500.0f, /*constant*/1.0f, /*linear*/0.01f, /*quadratic*/0.0015f);
        lights.push_back(light);
    };
    for (int i = 0; i < kInitialLights; ++i)
        spawnLight(i, kInitialLights);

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

    ForwardPipeline forwardPipeline;
    DeferredPipeline deferredPipeline;
    deferredPipeline.setAmbientColour(Vec3(0.035f, 0.035f, 0.045f));
    bool useDeferred = true;

    RenderTexture* forwardSceneRT = nullptr;
    int sceneRTWidth = 0, sceneRTHeight = 0;

    PostProcessChain postProcess;
    postProcess.addEffect(new ToneMapEffect());

    Log::info("RenderPipelineDemo: one material, Forward + GBuffer techniques, %zu lights, %zu boxes. T: switch pipeline",
        lights.size(), boxes.size());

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

        if (Input::IsKeyPressed(KEY_T))
        {
            useDeferred = !useDeferred;
            Log::info("Pipeline: %s", useDeferred ? "Deferred" : "Forward");
        }
        int width = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;

        if (width != sceneRTWidth || height != sceneRTHeight)
        {
            if (forwardSceneRT) { forwardSceneRT->release(); delete forwardSceneRT; }
            forwardSceneRT = new RenderTexture("pipeline_demo_forward_hdr", width, height, PF_RGBA16F, /*depthBuffer=*/true);
            forwardSceneRT->create();
            deferredPipeline.resize(width, height);
            postProcess.resize(width, height);
            sceneRTWidth = width;
            sceneRTHeight = height;
        }

        int nLights = (int)lights.size();
        for (int i = 0; i < nLights; ++i)
        {
            float phase = time * (0.25f + 0.03f * i) + i * (TwoPi / std::max(nLights, 1));
            float radius = 150.0f + 40.0f * (i % 3);
            float h = 60.0f + 25.0f * std::sin(time * 0.4f + i);
            lights[i]->setPosition(Vec3(std::cos(phase) * radius, h, std::sin(phase) * radius));
        }

        renderSystem.setProjection(camera.getProjectionMatrix(width / static_cast<float>(height)));
        renderSystem.setView(camera.getViewMatrix());

        // The queue never changes material when the pipeline changes. Each
        // pipeline selects its own strict technique from PipelineMaterial.
        RenderQueue queue;
        const int forwardLightCount = std::min(static_cast<int>(lights.size()),
                                               static_cast<int>(AURORA_MAX_LIGHTS));
        Light* const* forwardLights = lights.empty() ? nullptr : lights.data();
        queue.addOpaque(groundSM, pipelineMaterial, Mat4(), forwardLights, forwardLightCount);
        for (const BoxInstance& b : boxes)
            queue.addOpaque(boxSM, pipelineMaterial, b.model, forwardLights, forwardLightCount);

        Texture* colourTex = nullptr;
        Texture* depthTex = nullptr;

        if (useDeferred)
        {
            // Forward rendering installs per-item lights and therefore mutates
            // RenderSystem's active list. Rebuild the scene-wide list used by
            // DeferredPipeline before its lighting pass.
            renderSystem.clearLights();
            for (Light* light : lights) renderSystem.addLight(light);
            deferredPipeline.render(renderSystem, queue);
            colourTex = deferredPipeline.getColourTexture();
            depthTex = deferredPipeline.getDepthTexture();
        }
        else
        {
            renderSystem.setRenderTarget(forwardSceneRT);
            renderSystem.setViewport(0, 0, width, height);
            renderSystem.setClearColor(0.02f, 0.02f, 0.03f, 1.0f);
            renderSystem.clear();
            forwardPipeline.render(renderSystem, queue);
            colourTex = forwardSceneRT->getColourTexture();
            depthTex = forwardSceneRT->getDepthTexture();
        }

        postProcess.render(renderSystem, colourTex, depthTex, width, height);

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
        char line1[128];
        snprintf(line1, sizeof(line1), "FPS: %.1f   Pipeline: %s [T]", fpsDisplay, useDeferred ? "DEFERRED" : "FORWARD");
        batch.DrawText(10.0f, 10.0f, 16.0f, line1);
        char line2[128];
        snprintf(line2, sizeof(line2), "One Material: Forward + GBuffer techniques   Lights: %d",
                 (int)lights.size());
        batch.DrawText(10.0f, 30.0f, 16.0f, line2);
        batch.EndFrame();
        batch.DrawRenderBatch();

        window.swapBuffers();
    }

    batch.Shutdown();
    if (forwardSceneRT) { forwardSceneRT->release(); delete forwardSceneRT; }
    renderSystem.clearLights();
    for (Light* l : lights) delete l;
    MaterialManager::getSingleton().removeAll();
    mesh->release();
    delete mesh;
    GpuProgramManager::getSingleton().removeAll();
    RenderTextureManager::getSingleton().removeAll();
    renderSystem.shutdown();
    window.destroy();
    return 0;
}
