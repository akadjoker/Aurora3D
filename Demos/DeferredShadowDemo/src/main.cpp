/** ****************************************************************************
  DeferredShadowDemo - the RenderPipelineDemo scene rebuilt through Scene so
  the existing CSM caster collection/culling path remains the single source
  of truth. A shadowed directional sun is combined with six moving,
  unshadowed point lights.

  Keys: WASD+RMB fly, T/G change hour, L toggles the sun. (Cascade/heatmap debug
  overlays are Fase 6's job, not built here - this demo only proves the
  receiver shader samples real depth-texture shadows correctly.)
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/RenderPipeline.h"
#include "Aurora/PostProcess.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Texture.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Batch.h"
#include "Aurora/Shadow/CascadedShadowMap.h"
#include "Aurora/ImageBasedLighting.h"
#include "Aurora/Scene/Scene.h"
#include "Aurora/Scene/MeshManager.h"
#include "Aurora/Scene/Components/MeshRenderer.h"
#include "Aurora/Scene/Components/CameraComponent.h"
#include "Aurora/Scene/Components/FreeFlyComponent.h"
#include "Aurora/Scene/Components/LightComponent.h"
#include "Aurora/Platform/Timer.h"
#include "Aurora/Platform/Input.h"
#include "SDLPlatformWindow.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace Aurora;
using namespace Aurora::Scene;

static void buildProceduralHDREnvironment(std::vector<float>& pixels, int width, int height,
                                          const Light& sun)
{
    pixels.resize(static_cast<size_t>(width * height * 4));
    const Vec3 sunDirection = -sun.getDirection();
    const float sunHeight = sunDirection.y;
    const float daylight = sun.isVisible() ?
        std::max(0.0f, std::min(1.0f, (sunHeight + 0.08f) / 0.20f)) : 0.0f;
    for (int y = 0; y < height; ++y)
    {
        float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(height);
        float latitude = (v - 0.5f) * Pi;
        for (int x = 0; x < width; ++x)
        {
            float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(width);
            float longitude = (u - 0.5f) * TwoPi;
            Vec3 d(std::cos(latitude) * std::cos(longitude), std::sin(latitude),
                   std::cos(latitude) * std::sin(longitude));
            float skyHeight = std::max(0.0f, std::min(1.0f, d.y * 0.5f + 0.5f));
            float horizon = std::pow(std::max(0.0f, 1.0f - std::fabs(d.y)), 3.0f);
            Vec3 night = Vec3(0.002f, 0.004f, 0.012f) * (1.0f - skyHeight) +
                         Vec3(0.008f, 0.014f, 0.035f) * skyHeight;
            Vec3 day = Vec3(0.30f, 0.16f, 0.07f) * (1.0f - skyHeight) +
                       Vec3(0.025f, 0.12f, 0.38f) * skyHeight;
            float duskAmount = sun.isVisible() ?
                std::max(0.0f, 1.0f - std::fabs(sunHeight) / 0.45f) : 0.0f;
            Vec3 colour = night * (1.0f - daylight) + day * daylight +
                          Vec3(0.42f, 0.11f, 0.025f) * horizon * duskAmount;
            float sunDisc = sun.isVisible() ?
                std::pow(std::max(d.dot(sunDirection), 0.0f), 4096.0f) * 35.0f * daylight : 0.0f;
            float warm = std::max(0.0f, std::min(1.0f, sunHeight / 0.45f));
            Vec3 sunColour = Vec3(1.0f, 0.24f, 0.055f) * (1.0f - warm) +
                             Vec3(1.0f, 0.82f, 0.58f) * warm;
            colour += sunColour * sunDisc;
            size_t index = static_cast<size_t>((y * width + x) * 4);
            pixels[index + 0] = colour.x;
            pixels[index + 1] = colour.y;
            pixels[index + 2] = colour.z;
            pixels[index + 3] = 1.0f;
        }
    }
}

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("DeferredShadowDemo - T/G: hour, L: sun on/off", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }

#ifndef AURORA_SHADOW_DEMO_ASSET_DIR
#define AURORA_SHADOW_DEMO_ASSET_DIR "assets"
#endif
#ifndef AURORA_PIPELINE_SHADER_DIR
#define AURORA_PIPELINE_SHADER_DIR "Demos/RenderPipelineDemo/shaders"
#endif
    FileSystem::getSingleton().addSearchPath(AURORA_SHADOW_DEMO_ASSET_DIR);
    FileSystem::getSingleton().addSearchPath(AURORA_PIPELINE_SHADER_DIR);

    RenderSystem rs;
    if (!rs.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;

    Light initialSun(LT_DIRECTIONAL);
    initialSun.setDirection(Aurora::Scene::Scene::sunDirectionFromHour(9.0f));
    std::vector<float> environmentPixels;
    buildProceduralHDREnvironment(environmentPixels, 512, 256, initialSun);
    Texture environmentSource("pipeline_demo_environment");
    environmentSource.setFilter(TFO_TRILINEAR);
    environmentSource.setAddressMode(TAM_WRAP);
    ImageBasedLighting ibl;
    if (!environmentSource.loadFromMemory(512, 256, PF_RGBA16F, environmentPixels.data()) ||
        !ibl.create(rs, &environmentSource))
        Log::warning("DeferredShadowDemo: IBL precompute failed; using ambient fallback");
    else
        rs.setImageBasedLighting(&ibl);

    // ---- Shaders/materials ----
    GpuProgramManager& gpm = GpuProgramManager::getSingleton();
    if (!gpm.createProgramFromFile("csm_scene_vs", "shaders/csm_scene.vert", GpuProgram::VERTEX_PROGRAM) ||
        !gpm.createProgramFromFile("csm_scene_fs", "shaders/csm_scene.frag", GpuProgram::FRAGMENT_PROGRAM) ||
        !gpm.createProgramFromFile("shadow_caster_vs", "shaders/shadow_caster.vert", GpuProgram::VERTEX_PROGRAM) ||
        !gpm.createProgramFromFile("shadow_caster_fs", "shaders/shadow_caster.frag", GpuProgram::FRAGMENT_PROGRAM) ||
        !gpm.createProgramFromFile("deferred_shadow_gbuffer_vs", "gbuffer.vert", GpuProgram::VERTEX_PROGRAM) ||
        !gpm.createProgramFromFile("deferred_shadow_gbuffer_fs", "gbuffer.frag", GpuProgram::FRAGMENT_PROGRAM))
    {
        Log::error("DeferredShadowDemo: failed to load shaders");
        return 1;
    }

    // Separate materials for ground vs. pillars - Material::setCastShadows()
    // is a material-level flag, not per-object, so sharing one Material
    // between "the thing that shouldn't cast" and "the things that should"
    // silently turns shadow casting off for BOTH (bit both demo authors and
    // this one at first: the ground and the pillars were sharing litMat,
    // so disabling the ground's cast flag disabled every caster in the
    // scene - no shadow map ever got anything drawn into it).
    Material* litMat = MaterialManager::getSingleton().create("CSMLit");
    Pass* litPass = litMat->createTechnique()->createPass();
    litPass->setVertexProgram("csm_scene_vs");
    litPass->setFragmentProgram("csm_scene_fs");
    litPass->setDepthWrite(true);
    litPass->setDepthCheck(true);
    litPass->setCullingMode(CULL_CLOCKWISE);
    litPass->getFragmentProgramParameters()->setNamedConstant("uColor", 0.62f, 0.66f, 0.74f);
    Pass* litGBufferPass = litMat->createTechnique(
        Technique::SCHEME_GBUFFER, "GBuffer")->createPass();
    litGBufferPass->setVertexProgram("deferred_shadow_gbuffer_vs");
    litGBufferPass->setFragmentProgram("deferred_shadow_gbuffer_fs");
    litGBufferPass->setDepthWrite(true);
    litGBufferPass->setDepthCheck(true);
    litGBufferPass->setCullingMode(CULL_CLOCKWISE);
    litGBufferPass->getFragmentProgramParameters()->setNamedConstant("uAlbedo", 0.62f, 0.66f, 0.74f);

    // A shared mesh does not imply a shared surface colour. Build a compact
    // palette by cloning the complete Forward + GBuffer material, then only
    // override each technique's albedo parameter. This also validates that
    // material cloning preserves strict pipeline techniques.
    const Vec3 boxColours[] = {
        Vec3(0.72f, 0.18f, 0.12f), Vec3(0.16f, 0.48f, 0.78f),
        Vec3(0.16f, 0.62f, 0.30f), Vec3(0.72f, 0.52f, 0.12f),
        Vec3(0.48f, 0.20f, 0.72f), Vec3(0.12f, 0.62f, 0.66f),
        Vec3(0.72f, 0.26f, 0.48f), Vec3(0.62f, 0.62f, 0.68f)
    };
    const float boxMetallic[] = { 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.85f, 0.0f, 0.3f };
    const float boxRoughness[] = { 0.18f, 0.35f, 0.75f, 0.12f, 0.32f, 0.65f, 0.5f, 0.25f };
    const Vec3 boxEmissive[] = {
        Vec3(0.0f), Vec3(0.0f), Vec3(0.0f), Vec3(0.0f),
        Vec3(0.0f), Vec3(0.0f, 2.4f, 3.2f), Vec3(3.0f, 0.2f, 0.8f), Vec3(0.0f)
    };
    const auto setPBRConstants = [&](Pass* pass, size_t index)
    {
        GpuProgramParameters* params = pass->getFragmentProgramParameters();
        params->setNamedConstant("uMetallic", boxMetallic[index]);
        params->setNamedConstant("uRoughness", boxRoughness[index]);
        params->setNamedConstant("uAO", 1.0f);
        params->setNamedConstant("uEmissive", boxEmissive[index].x,
            boxEmissive[index].y, boxEmissive[index].z);
    };
    std::vector<Material*> boxMaterials;
    litPass->getFragmentProgramParameters()->setNamedConstant(
        "uColor", boxColours[0].x, boxColours[0].y, boxColours[0].z);
    litGBufferPass->getFragmentProgramParameters()->setNamedConstant(
        "uAlbedo", boxColours[0].x, boxColours[0].y, boxColours[0].z);
    setPBRConstants(litPass, 0);
    setPBRConstants(litGBufferPass, 0);
    boxMaterials.push_back(litMat);
    for (size_t i = 1; i < sizeof(boxColours) / sizeof(boxColours[0]); ++i)
    {
        char materialName[32];
        std::snprintf(materialName, sizeof(materialName), "CSMLit_%zu", i);
        Material* variant = MaterialManager::getSingleton().clone("CSMLit", materialName);
        Pass* forwardVariant = variant->getTechnique(Technique::SCHEME_FORWARD, false)->getPasses()[0];
        Pass* gbufferVariant = variant->getTechnique(Technique::SCHEME_GBUFFER, false)->getPasses()[0];
        forwardVariant->getFragmentProgramParameters()->setNamedConstant(
            "uColor", boxColours[i].x, boxColours[i].y, boxColours[i].z);
        gbufferVariant->getFragmentProgramParameters()->setNamedConstant(
            "uAlbedo", boxColours[i].x, boxColours[i].y, boxColours[i].z);
        setPBRConstants(forwardVariant, i);
        setPBRConstants(gbufferVariant, i);
        boxMaterials.push_back(variant);
    }

    Material* groundMat = MaterialManager::getSingleton().create("CSMGround");
    Pass* groundPass = groundMat->createTechnique()->createPass();
    groundPass->setVertexProgram("csm_scene_vs");
    groundPass->setFragmentProgram("csm_scene_fs");
    groundPass->setDepthWrite(true);
    groundPass->setDepthCheck(true);
    groundPass->setCullingMode(CULL_CLOCKWISE);
    groundPass->getFragmentProgramParameters()->setNamedConstant("uColor", 0.34f, 0.38f, 0.31f);
    Pass* groundGBufferPass = groundMat->createTechnique(
        Technique::SCHEME_GBUFFER, "GBuffer")->createPass();
    groundGBufferPass->setVertexProgram("deferred_shadow_gbuffer_vs");
    groundGBufferPass->setFragmentProgram("deferred_shadow_gbuffer_fs");
    groundGBufferPass->setDepthWrite(true);
    groundGBufferPass->setDepthCheck(true);
    groundGBufferPass->setCullingMode(CULL_CLOCKWISE);
    groundGBufferPass->getFragmentProgramParameters()->setNamedConstant("uAlbedo", 0.34f, 0.38f, 0.31f);
    groundPass->getFragmentProgramParameters()->setNamedConstant("uMetallic", 0.0f);
    groundPass->getFragmentProgramParameters()->setNamedConstant("uRoughness", 0.9f);
    groundPass->getFragmentProgramParameters()->setNamedConstant("uAO", 1.0f);
    groundPass->getFragmentProgramParameters()->setNamedConstant("uEmissive", 0.0f, 0.0f, 0.0f);
    groundGBufferPass->getFragmentProgramParameters()->setNamedConstant("uMetallic", 0.0f);
    groundGBufferPass->getFragmentProgramParameters()->setNamedConstant("uRoughness", 0.9f);
    groundGBufferPass->getFragmentProgramParameters()->setNamedConstant("uAO", 1.0f);
    groundGBufferPass->getFragmentProgramParameters()->setNamedConstant("uEmissive", 0.0f, 0.0f, 0.0f);
    groundMat->setCastShadows(false);

    Material* casterMat = MaterialManager::getSingleton().create("CSMCaster");
    Pass* casterPass = casterMat->createTechnique()->createPass();
    casterPass->setVertexProgram("shadow_caster_vs");
    casterPass->setFragmentProgram("shadow_caster_fs");
    casterPass->setDepthWrite(true);
    casterPass->setDepthCheck(true);
    casterPass->setCullingMode(CULL_CLOCKWISE);

    // ---- Scene: big ground + a spread-out grid of pillars (ShadowsDemo-style) ----
    MeshManager& meshMgr = MeshManager::getSingleton();
    Mesh* groundMesh = meshMgr.createPlane("ground", 600.0f, 600.0f, 40.0f);
    Mesh* pillarMesh = meshMgr.createBox("pillar", 4.0f, 22.0f, 4.0f);

    Aurora::Scene::Scene scene;

    {
        GameObject* groundGo = scene.create("Ground");
        MeshRenderer* mr = groundGo->addComponent<MeshRenderer>();
        mr->setMesh(groundMesh);
        mr->setMaterial(groundMat);
    }

    const int gridN = 4;
    const float spacing = 55.0f;
    for (int gx = -gridN; gx <= gridN; ++gx)
    {
        for (int gz = -gridN; gz <= gridN; ++gz)
        {
            char name[32];
            std::snprintf(name, sizeof(name), "Pillar_%d_%d", gx, gz);
            GameObject* go = scene.create(name);
            go->setPosition(Vec3(gx * spacing, 11.0f, gz * spacing));
            MeshRenderer* mr = go->addComponent<MeshRenderer>();
            mr->setMesh(pillarMesh);
            size_t colourIndex = static_cast<size_t>(
                (gx + gridN) + (gz + gridN) * 3) % boxMaterials.size();
            mr->setMaterial(boxMaterials[colourIndex]);
        }
    }

    GameObject* camGo = scene.create("Camera");
    camGo->setPosition(Vec3(0.0f, 60.0f, 160.0f));
    camGo->lookAt(Vec3(0.0f, 10.0f, 0.0f));
    CameraComponent* cam = camGo->addComponent<CameraComponent>();
    cam->setNearClip(0.5f);
    cam->setFarClip(3700.0f);
    camGo->addComponent<FreeFlyComponent>()->setMoveSpeed(90.0f);
    scene.setActiveCamera(cam);

    // Same number and type of effect lights as RenderPipelineDemo. They are
    // intentionally unshadowed: the CSM belongs to the directional sun;
    // positional shadows will later use a separate shadow atlas/update
    // budget rather than multiplying the cascade path.
    std::vector<GameObject*> pointLightObjects;
    for (int i = 0; i < 6; ++i)
    {
        char name[32];
        std::snprintf(name, sizeof(name), "EffectLight_%d", i);
        GameObject* lightGo = scene.create(name);
        Light& light = lightGo->addComponent<LightComponent>(LT_POINT)->getLight();
        float phase = TwoPi * i / 6.0f;
        // PBR radiance is intentionally HDR. ACES maps this back to display
        // range after inverse-square/range attenuation and the BRDF's 1/pi.
        const float effectEnergy = 14.0f;
        light.setDiffuseColour(
            effectEnergy * (0.5f + 0.5f * std::cos(phase)),
            effectEnergy * (0.5f + 0.5f * std::cos(phase + TwoPi / 3.0f)),
            effectEnergy * (0.5f + 0.5f * std::cos(phase + 2.0f * TwoPi / 3.0f)));
        light.setAttenuation(220.0f, 1.0f, 0.01f, 0.0015f);
        pointLightObjects.push_back(lightGo);
    }

    scene.setSunColours(Vec3(3.2f, 3.0f, 2.7f), Vec3(4.2f, 0.65f, 0.10f));
    scene.setAmbientColour(Vec3(0.035f, 0.04f, 0.05f));

    DeferredPipeline* deferred = new DeferredPipeline();
    deferred->setAmbientColour(scene.getAmbientColour());
    rs.setRenderPipeline(deferred);

    PostProcessChain* postProcess = new PostProcessChain();
    ToneMapEffect* toneMap = new ToneMapEffect();
    toneMap->setExposure(0.72f);
    postProcess->addEffect(toneMap);
    int renderWidth = 0;
    int renderHeight = 0;

    // ---- Cascaded shadow map ----
    CascadedShadowMap csm;
    if (!csm.create(/*resolution=*/2048, /*numCascades=*/4))
    {
        Log::error("DeferredShadowDemo: CascadedShadowMap::create failed");
        return 1;
    }
    // Start below the shared default so this demo can expose whether the
    // apparent contact gap comes from depth bias. Runtime controls below
    // make the comparison immediate without recompiling.
    csm.setConstantBiasScale(0.5f);

    float sunHour = 9.0f;
    float lastDayHour = sunHour;
    scene.setSunHour(sunHour);
    bool environmentDirty = false;
    float elapsed = 0.0f;
    bool showCascades = false;
    bool useIBL = ibl.isReady();

    BatchRenderer hud;
    if (!hud.Init())
        return 1;
    hud.Resize(window.getWidth(), window.getHeight());

    Log::info("DeferredShadowDemo: WASD+RMB fly, T/G: change hour, L: sun on/off");

    Aurora::Timer timer;
    while (window.isOpen())
    {
        timer.tick();
        float dt = timer.getDeltaTime();
        elapsed += dt;

        window.pollEvents();
        if (window.isMinimized()) continue;

        if (Input::IsKeyPressed(KEY_L))
        {
            if (scene.getSunHour() < 0.0f)
                sunHour = lastDayHour;
            else
            {
                lastDayHour = sunHour;
                sunHour = -1.0f;
            }
            environmentDirty = true;
        }
        if (Input::IsKeyPressed(KEY_I) && ibl.isReady())
        {
            useIBL = !useIBL;
            rs.setImageBasedLighting(useIBL ? &ibl : nullptr);
        }
        if (Input::IsKeyPressed(KEY_C))
        {
            showCascades = !showCascades;
            deferred->setDebugShowCascades(showCascades);
        }
        if (Input::IsKeyPressed(KEY_P))
            csm.setConstantBiasScale(std::max(0.0f, csm.getConstantBiasScale() - 0.1f));
        if (Input::IsKeyPressed(KEY_O))
            csm.setConstantBiasScale(csm.getConstantBiasScale() + 0.1f);
        if (Input::IsKeyDown(KEY_T)) { sunHour += 2.0f * dt; environmentDirty = true; }
        if (Input::IsKeyDown(KEY_G)) { sunHour -= 2.0f * dt; environmentDirty = true; }
        scene.setSunHour(sunHour);
        sunHour = scene.getSunHour();
        if (sunHour >= 0.0f) lastDayHour = sunHour;

        // Direction, CSM and the analytic sky update immediately. Commit the
        // expensive cubemap convolutions once, when the edit is finished.
        const bool commitEnvironment = environmentDirty &&
            (Input::IsKeyReleased(KEY_T) || Input::IsKeyReleased(KEY_G) ||
             Input::IsKeyPressed(KEY_L));
        if (commitEnvironment)
        {
            buildProceduralHDREnvironment(
                environmentPixels, 512, 256, scene.getSunLight());
            const bool rebuilt = environmentSource.loadFromMemory(
                512, 256, PF_RGBA16F, environmentPixels.data()) &&
                ibl.create(rs, &environmentSource);
            if (!rebuilt)
            {
                Log::warning("DeferredShadowDemo: time-of-day IBL rebuild failed");
                useIBL = false;
            }
            rs.setImageBasedLighting((useIBL && ibl.isReady()) ? &ibl : nullptr);
            environmentDirty = false;
        }

        for (size_t i = 0; i < pointLightObjects.size(); ++i)
        {
            float phase = elapsed * (0.35f + 0.04f * static_cast<float>(i)) +
                          TwoPi * static_cast<float>(i) / static_cast<float>(pointLightObjects.size());
            float radius = 115.0f + 18.0f * static_cast<float>(i % 3);
            pointLightObjects[i]->setPosition(Vec3(
                std::cos(phase) * radius,
                35.0f + 18.0f * std::sin(elapsed * 0.6f + static_cast<float>(i)),
                std::sin(phase) * radius));
        }

        int width = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;
        float aspect = (float)width / (float)height;

        if (width != renderWidth || height != renderHeight)
        {
            if (!deferred->resize(width, height) || !postProcess->resize(width, height))
            {
                Log::error("DeferredShadowDemo: could not create render targets at %dx%d", width, height);
                break;
            }
            renderWidth = width;
            renderHeight = height;
        }

        scene.update(dt);

        // ---- Shadow pass: fills csm's array texture, one layer per cascade ----
        scene.updateShadowMaps(rs, csm, casterMat, aspect);

        // ---- Main pass ----
        rs.setShadowMap(scene.getSunLight().isVisible() ? &csm : nullptr);
        rs.setRenderTarget(nullptr);
        rs.setViewport(0, 0, width, height);
        rs.setClearColor(0.45f, 0.55f, 0.7f, 1.0f);
        rs.resetFrameStats();
        rs.clear();

        scene.render(rs, aspect);
        rs.setShadowMap(nullptr);

        postProcess->render(rs, deferred->getColourTexture(), deferred->getDepthTexture(), width, height);

        Mat4 ortho2D = Mat4::Ortho(0.0f, (float)width, (float)height, 0.0f, -1.0f, 1.0f);
        hud.Resize(width, height);
        hud.SetProjection(ortho2D);
        hud.SetDepthTest(false);
        hud.SetDepthWrite(false);
        hud.SetBlend(true);
        hud.SetCullFace(false);
        hud.BeginFrame();
        hud.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
        char line[160];
        RenderSystem::FrameStats fs = rs.getFrameStats();
        const char* sunState = (sunHour < 0.0f) ? "OFF" : "ON";
        std::snprintf(line, sizeof(line), "FPS %.0f | draws %zu | IBL %s [I] | CSM %s [C] | bias %.2f [P/O] | sun %s %.1fh [T/G,L]",
            (dt > 0.0f) ? 1.0f / dt : 0.0f, fs.drawCalls,
            useIBL ? "ON" : "OFF", showCascades ? "DEBUG" : "SHADED",
            csm.getConstantBiasScale(), sunState, sunHour);
        hud.DrawText(10.0f, 10.0f, 16.0f, line);
        hud.EndFrame();
        hud.DrawRenderBatch();

        window.swapBuffers();
    }

    hud.Shutdown();
    csm.release();
    rs.setImageBasedLighting(nullptr);
    ibl.release();
    environmentSource.release();
    delete postProcess;
    MaterialManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    TextureManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    rs.shutdown();
    window.destroy();
    return 0;
}
