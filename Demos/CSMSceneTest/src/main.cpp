/** ****************************************************************************
  CSMSceneTest - Fase 3 end-to-end test for the CSM plan (see
  /home/djoker/.claude/plans/glowing-sprouting-umbrella.md): a ground plane
  + a grid of boxes, a directional light, real Scene::updateShadowMaps() +
  CascadedShadowMap + ForwardPipeline. First demo where a shadow actually
  gets sampled from a real depth texture instead of a stencil volume.

  Keys: WASD+RMB fly, L toggles light rotation. (Cascade/heatmap debug
  overlays are Fase 6's job, not built here - this demo only proves the
  receiver shader samples real depth-texture shadows correctly.)
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Texture.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Batch.h"
#include "Aurora/Shadow/CascadedShadowMap.h"
#include "Aurora/Scene/Scene.h"
#include "Aurora/Scene/MeshManager.h"
#include "Aurora/Scene/Components/MeshRenderer.h"
#include "Aurora/Scene/Components/CameraComponent.h"
#include "Aurora/Scene/Components/FreeFlyComponent.h"
#include "Aurora/Platform/Timer.h"
#include "Aurora/Platform/Input.h"
#include "SDLPlatformWindow.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace Aurora;
using namespace Aurora::Scene;

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("CSMSceneTest - WASD+RMB fly, L: rotate light, F5: show cascade 0", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }

    FileSystem::getSingleton().addSearchPath("../assets");

    RenderSystem rs;
    if (!rs.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;

    // ---- Shaders/materials ----
    GpuProgramManager& gpm = GpuProgramManager::getSingleton();
    if (!gpm.createProgramFromFile("csm_scene_vs", "shaders/csm_scene.vert", GpuProgram::VERTEX_PROGRAM) ||
        !gpm.createProgramFromFile("csm_scene_fs", "shaders/csm_scene.frag", GpuProgram::FRAGMENT_PROGRAM) ||
        !gpm.createProgramFromFile("shadow_caster_vs", "shaders/shadow_caster.vert", GpuProgram::VERTEX_PROGRAM) ||
        !gpm.createProgramFromFile("shadow_caster_fs", "shaders/shadow_caster.frag", GpuProgram::FRAGMENT_PROGRAM))
    {
        Log::error("CSMSceneTest: failed to load shaders");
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

    Material* groundMat = MaterialManager::getSingleton().create("CSMGround");
    Pass* groundPass = groundMat->createTechnique()->createPass();
    groundPass->setVertexProgram("csm_scene_vs");
    groundPass->setFragmentProgram("csm_scene_fs");
    groundPass->setDepthWrite(true);
    groundPass->setDepthCheck(true);
    groundPass->setCullingMode(CULL_CLOCKWISE);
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
            mr->setMaterial(litMat);
        }
    }

    GameObject* camGo = scene.create("Camera");
    camGo->setPosition(Vec3(0.0f, 60.0f, 160.0f));
    camGo->lookAt(Vec3(0.0f, 10.0f, 0.0f));
    CameraComponent* cam = camGo->addComponent<CameraComponent>();
    cam->setNearClip(0.5f);
    cam->setFarClip(700.0f);
    camGo->addComponent<FreeFlyComponent>()->setMoveSpeed(90.0f);
    scene.setActiveCamera(cam);

    // ---- Cascaded shadow map ----
    CascadedShadowMap csm;
    if (!csm.create(/*resolution=*/1024, /*numCascades=*/4))
    {
        Log::error("CSMSceneTest: CascadedShadowMap::create failed");
        return 1;
    }

    bool rotateLight = true;
    float lightAngle = 60.0f;

    BatchRenderer hud;
    if (!hud.Init())
        return 1;
    hud.Resize(window.getWidth(), window.getHeight());

    Log::info("CSMSceneTest: WASD+RMB fly, L: toggle light rotation");

    Aurora::Timer timer;
    while (window.isOpen())
    {
        timer.tick();
        float dt = timer.getDeltaTime();

        window.pollEvents();
        if (window.isMinimized()) continue;

        if (Input::IsKeyPressed(KEY_L)) rotateLight = !rotateLight;
        if (rotateLight) lightAngle += 12.0f * dt;

        Vec3 lightDir = Vec3(std::cos(degToRad(lightAngle)) * 0.6f, -1.0f,
                              std::sin(degToRad(lightAngle)) * 0.6f).normalized();

        int width = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;
        float aspect = (float)width / (float)height;

        scene.update(dt);

        // ---- Shadow pass: fills csm's array texture, one layer per cascade ----
        scene.updateShadowMaps(rs, lightDir, csm, casterMat, aspect);

        // ---- Main pass ----
        rs.setShadowMap(&csm);
        rs.setRenderTarget(nullptr);
        rs.setViewport(0, 0, width, height);
        rs.setClearColor(0.45f, 0.55f, 0.7f, 1.0f);
        rs.resetFrameStats();
        rs.clear();

        litPass->getFragmentProgramParameters()->setNamedConstant("uColor", 0.75f, 0.72f, 0.68f);
        litPass->getFragmentProgramParameters()->setNamedConstant("uLightDir", lightDir.x, lightDir.y, lightDir.z);
        litPass->getFragmentProgramParameters()->setNamedConstant("uLightColour", 1.0f, 0.97f, 0.9f);
        litPass->getFragmentProgramParameters()->setNamedConstant("uAmbient", 0.18f, 0.19f, 0.22f);

        scene.render(rs, aspect);
        rs.setShadowMap(nullptr);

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
        std::snprintf(line, sizeof(line), "FPS %.0f | drawcalls %zu | light angle %.0f (L: %s)",
            (dt > 0.0f) ? 1.0f / dt : 0.0f, fs.drawCalls, lightAngle,
            rotateLight ? "stop" : "start");
        hud.DrawText(10.0f, 10.0f, 16.0f, line);
        hud.EndFrame();
        hud.DrawRenderBatch();

        window.swapBuffers();
    }

    hud.Shutdown();
    csm.release();
    MaterialManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    TextureManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    rs.shutdown();
    window.destroy();
    return 0;
}
