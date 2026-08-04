/** ****************************************************************************
  RenderPipelineDemo - validates the pipeline-aware material contract.
  One Material owns a Forward technique and a G-buffer technique. Press T
  to render the same queue through ForwardPipeline or DeferredPipeline.
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/RenderPipeline.h"
#include "Aurora/RenderQueue.h"
#include "Aurora/Scene/MeshManager.h"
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
#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>

using namespace Aurora;
using Clock = std::chrono::steady_clock;

namespace
{

const int kInitialLights = 6;

Vec3 rainbow(float hue01)
{
    return Vec3(
        0.5f + 0.5f * cosf(TwoPi * (hue01 + 0.0f)),
        0.5f + 0.5f * cosf(TwoPi * (hue01 + 0.3333f)),
        0.5f + 0.5f * cosf(TwoPi * (hue01 + 0.6667f)));
}

void buildMaterialMaps(std::vector<unsigned char>& normalPixels,
                       std::vector<unsigned char>& aoPixels,
                       std::vector<unsigned char>& emissivePixels,
                       int size)
{
    normalPixels.resize(static_cast<size_t>(size * size * 4));
    aoPixels.resize(static_cast<size_t>(size * size * 4));
    emissivePixels.resize(static_cast<size_t>(size * size * 4));
    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            const float u = (x + 0.5f) / static_cast<float>(size);
            const float v = (y + 0.5f) / static_cast<float>(size);
            const float phaseX = u * TwoPi * 4.0f;
            const float phaseY = v * TwoPi * 4.0f;
            Vec3 n(-std::cos(phaseX) * std::sin(phaseY) * 0.55f,
                   -std::sin(phaseX) * std::cos(phaseY) * 0.55f, 1.0f);
            n = n.normalized();
            const float cellU = std::fabs(std::fmod(u * 8.0f, 1.0f) - 0.5f) * 2.0f;
            const float cellV = std::fabs(std::fmod(v * 8.0f, 1.0f) - 0.5f) * 2.0f;
            const float seam = std::min(cellU, cellV);
            const unsigned char ao = static_cast<unsigned char>(
                255.0f * std::max(0.28f, std::min(1.0f, seam * 5.0f)));
            const bool emissiveLine = (x % (size / 8) < 2) || (y % (size / 8) < 2);
            const size_t i = static_cast<size_t>((y * size + x) * 4);
            normalPixels[i + 0] = static_cast<unsigned char>((n.x * 0.5f + 0.5f) * 255.0f);
            normalPixels[i + 1] = static_cast<unsigned char>((n.y * 0.5f + 0.5f) * 255.0f);
            normalPixels[i + 2] = static_cast<unsigned char>((n.z * 0.5f + 0.5f) * 255.0f);
            normalPixels[i + 3] = 255;
            aoPixels[i + 0] = aoPixels[i + 1] = aoPixels[i + 2] = ao;
            aoPixels[i + 3] = 255;
            emissivePixels[i + 0] = emissiveLine ? 255 : 0;
            emissivePixels[i + 1] = emissiveLine ? 110 : 0;
            emissivePixels[i + 2] = emissiveLine ? 20 : 0;
            emissivePixels[i + 3] = 255;
        }
    }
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
#ifndef AURORA_ENGINE_ASSET_DIR
#define AURORA_ENGINE_ASSET_DIR "assets"
#endif
    FileSystem::getSingleton().addSearchPath(std::string(AURORA_RENDER_DEMO_ASSET_DIR) + "/shaders");
    FileSystem::getSingleton().addSearchPath(AURORA_ENGINE_ASSET_DIR);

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

    std::vector<unsigned char> normalPixels, aoPixels, emissivePixels;
    buildMaterialMaps(normalPixels, aoPixels, emissivePixels, 128);
    Texture normalMap("pipeline_normal_map");
    Texture aoMap("pipeline_ao_map");
    Texture emissiveMap("pipeline_emissive_map");
    normalMap.setAddressMode(TAM_WRAP);
    aoMap.setAddressMode(TAM_WRAP);
    emissiveMap.setAddressMode(TAM_WRAP);
    if (!normalMap.loadFromMemory(128, 128, PF_R8G8B8A8, normalPixels.data()) ||
        !aoMap.loadFromMemory(128, 128, PF_R8G8B8A8, aoPixels.data()) ||
        !emissiveMap.loadFromMemory(128, 128, PF_R8G8B8A8, emissivePixels.data()))
    {
        Log::error("RenderPipelineDemo: could not create PBR material maps");
        return 1;
    }
    forwardPass->addTextureUnit(1, &normalMap, "uNormalTex");
    forwardPass->addTextureUnit(3, &aoMap, "uAOTex");
    forwardPass->addTextureUnit(4, &emissiveMap, "uEmissiveTex");
    gbufferPass->addTextureUnit(1, &normalMap, "uNormalTex");
    gbufferPass->addTextureUnit(3, &aoMap, "uAOTex");
    gbufferPass->addTextureUnit(4, &emissiveMap, "uEmissiveTex");
    forwardPass->getFragmentProgramParameters()->setNamedConstant("uAlbedo", 0.52f, 0.58f, 0.68f);
    forwardPass->getFragmentProgramParameters()->setNamedConstant("uMetallic", 0.15f);
    forwardPass->getFragmentProgramParameters()->setNamedConstant("uRoughness", 0.35f);
    forwardPass->getFragmentProgramParameters()->setNamedConstant("uAO", 1.0f);
    forwardPass->getFragmentProgramParameters()->setNamedConstant("uEmissive", 1.8f, 0.65f, 0.12f);
    gbufferPass->getFragmentProgramParameters()->setNamedConstant("uAlbedo", 0.52f, 0.58f, 0.68f);
    gbufferPass->getFragmentProgramParameters()->setNamedConstant("uMetallic", 0.15f);
    gbufferPass->getFragmentProgramParameters()->setNamedConstant("uRoughness", 0.35f);
    gbufferPass->getFragmentProgramParameters()->setNamedConstant("uAO", 1.0f);
    gbufferPass->getFragmentProgramParameters()->setNamedConstant("uEmissive", 1.8f, 0.65f, 0.12f);

    Scene::MeshManager& meshManager = Scene::MeshManager::getSingleton();
    Mesh* groundMesh = meshManager.createPlane("pipeline_ground", 440.0f, 440.0f);
    Mesh* boxMesh = meshManager.createBox("pipeline_box", 16.0f, 20.0f, 16.0f);
    SubMesh* groundSM = groundMesh->getSubMeshes().front();
    SubMesh* boxSM = boxMesh->getSubMeshes().front();


    struct BoxInstance { Mat4 model; Vec3 colour; };
    std::vector<BoxInstance> boxes;
    const int gridN = 4;
    const float gridSpacing = 24.0f;
    bool debugSingleBox = false;
    if (debugSingleBox)
    {
        BoxInstance b;
        b.model = Mat4::Translate(0.0f, 10.0f, 0.0f);
        b.colour = Vec3(0.8f, 0.2f, 0.2f);
        boxes.push_back(b);
    }
    else
    for (int gx = -gridN; gx <= gridN; ++gx)
    {
        for (int gz = -gridN; gz <= gridN; ++gz)
        {
            BoxInstance b;
            b.model = Mat4::Translate(gx * gridSpacing, 10.0f, gz * gridSpacing);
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

    PostProcessChain* postProcess = new PostProcessChain();
    postProcess->addEffect(new ToneMapEffect());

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
            RenderTexture* newForwardSceneRT = new RenderTexture(
                "pipeline_demo_forward_hdr", width, height, PF_RGBA16F, /*depthBuffer=*/true);
            if (!newForwardSceneRT->create() ||
                !deferredPipeline.resize(width, height) ||
                !postProcess->resize(width, height))
            {
                newForwardSceneRT->release();
                delete newForwardSceneRT;
                Log::error("RenderPipelineDemo: could not create complete render targets at %dx%d", width, height);
                break;
            }
            if (forwardSceneRT) { forwardSceneRT->release(); delete forwardSceneRT; }
            forwardSceneRT = newForwardSceneRT;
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

        postProcess->render(renderSystem, colourTex, depthTex, width, height);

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
    delete postProcess;
    renderSystem.clearLights();
    for (Light* l : lights) delete l;
    MaterialManager::getSingleton().removeAll();
    emissiveMap.release();
    aoMap.release();
    normalMap.release();
    meshManager.removeAll();
    GpuProgramManager::getSingleton().removeAll();
    RenderTextureManager::getSingleton().removeAll();
    renderSystem.shutdown();
    window.destroy();
    return 0;
}
