// CSShadowsDemo - real-asset, open-world test for Cascaded Shadow Maps (see
// /home/djoker/.claude/plans/glowing-sprouting-umbrella.md): the same
// column-grid + Athene scene as ShadowsDemo, at a bigger scale (9x9 grid,
// 3600x3600 ground), but lit and shadowed entirely through
// Scene::updateShadowMaps() + CascadedShadowMap - a real depth-texture CSM
// pipeline, not stencil shadow volumes.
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

namespace
{

GameObject* makeCaster(Aurora::Scene::Scene& scene, const char* name, Mesh* mesh, Material* mat, const Vec3& pos)
{
    GameObject* go = scene.create(name);
    go->setPosition(pos);
    MeshRenderer* mr = go->addComponent<MeshRenderer>();
    mr->setMesh(mesh);
    mr->setMaterial(mat);
    return go;
}

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("CSShadowsDemo - CSM, WASD+RMB fly, L: toggle light rotation", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }

    // See PowerplantDemo's own comment on this call - no demo here ever
    // enabled vsync, so FPS was uncapped and unpaced, the classic cause of
    // an FPS counter (and frame timing) looking like it's always jumping.
    window.setVSync(true);

    FileSystem::getSingleton().addSearchPath("../assets");

    RenderSystem rs;
    if (!rs.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;

    // ---- Shaders/materials (same csm_scene/shadow_caster pair as CSMSceneTest) ----
    GpuProgramManager& gpm = GpuProgramManager::getSingleton();
    if (!gpm.createProgramFromFile("csm_scene_vs", "shaders/csm_scene.vert", GpuProgram::VERTEX_PROGRAM) ||
        !gpm.createProgramFromFile("csm_scene_fs", "shaders/csm_scene.frag", GpuProgram::FRAGMENT_PROGRAM) ||
        !gpm.createProgramFromFile("shadow_caster_vs", "shaders/shadow_caster.vert", GpuProgram::VERTEX_PROGRAM) ||
        !gpm.createProgramFromFile("shadow_caster_fs", "shaders/shadow_caster.frag", GpuProgram::FRAGMENT_PROGRAM))
    {
        Log::error("CSShadowsDemo: failed to load shaders");
        return 1;
    }

    // Same rockwall texture the original Ogre ShadowsDemo uses for both the
    // columns and the floor (see assets/materials/rockwall_ambient.material.json).
    Texture* rockwallTex = TextureManager::getSingleton().createManual("CSShadowsRockwall");
    if (!rockwallTex->loadFromFile("textures/rockwall.tga"))
        Log::error("CSShadowsDemo: failed to load textures/rockwall.tga");

    Material* litMat = MaterialManager::getSingleton().create("CSShadowsLit");
    Pass* litPass = litMat->createTechnique()->createPass();
    litPass->setVertexProgram("csm_scene_vs");
    litPass->setFragmentProgram("csm_scene_fs");
    litPass->setDepthWrite(true);
    litPass->setDepthCheck(true);
    // column.mesh/athene.mesh are Ogre-imported assets - the original
    // ShadowsDemo's rockwall/athene materials use cull_mode "none" for them
    // (see assets/materials/rockwall_ambient.material.json), not the
    // clockwise convention Aurora's own procedural meshes use.
    litPass->setCullingMode(CULL_NONE);
    litPass->addTextureUnit(0, rockwallTex, "uColorTex");

    Material* groundMat = MaterialManager::getSingleton().create("CSShadowsGround");
    Pass* groundPass = groundMat->createTechnique()->createPass();
    groundPass->setVertexProgram("csm_scene_vs");
    groundPass->setFragmentProgram("csm_scene_fs");
    groundPass->setDepthWrite(true);
    groundPass->setDepthCheck(true);
    groundPass->setCullingMode(CULL_CLOCKWISE);
    groundPass->addTextureUnit(0, rockwallTex, "uColorTex");
    groundMat->setCastShadows(false);

    Material* casterMat = MaterialManager::getSingleton().create("CSShadowsCaster");
    Pass* casterPass = casterMat->createTechnique()->createPass();
    casterPass->setVertexProgram("shadow_caster_vs");
    casterPass->setFragmentProgram("shadow_caster_fs");
    casterPass->setDepthWrite(true);
    casterPass->setDepthCheck(true);
    casterPass->setCullingMode(CULL_NONE);

    // ---- Real mesh assets ----
    MeshManager& meshMgr = MeshManager::getSingleton();
    Mesh* columnMesh = meshMgr.load("column", "models/column.mesh");
    Mesh* atheneMesh = meshMgr.load("athene", "models/athene.mesh");
    if (!columnMesh || !atheneMesh)
    {
        Log::error("CSShadowsDemo: failed to load column.mesh/athene.mesh");
        return 1;
    }

    BoundingBox colB = columnMesh->getBoundingBox();
    BoundingBox athB = atheneMesh->getBoundingBox();
    Log::info("CSShadowsDemo: column bounds (%.1f,%.1f,%.1f)-(%.1f,%.1f,%.1f)",
        colB.min.x, colB.min.y, colB.min.z, colB.max.x, colB.max.y, colB.max.z);

    const float kColumnSpacing = 300.0f;
    const float columnHeight = colB.max.y - colB.min.y;

    // Opened-up scale vs. the original ShadowsDemo: 9x9 column grid, big ground.
    // segX/segZ=24: a single 2-triangle quad this large produces visible
    // interpolation artifacts (vViewDepth/vWorldPos going wrong near the
    // horizon at a grazing view angle, briefly misclassifying a cascade) -
    // subdividing keeps every triangle's perspective interpolation sane.
    Mesh* groundMesh = meshMgr.createPlane("ground", 3600.0f, 3600.0f, 80.0f, 24, 24);

    Aurora::Scene::Scene scene;

    {
        GameObject* groundGo = scene.create("Ground");
        MeshRenderer* mr = groundGo->addComponent<MeshRenderer>();
        mr->setMesh(groundMesh);
        mr->setMaterial(groundMat);
    }

    for (int gx = -4; gx <= 4; ++gx)
    {
        for (int gz = -4; gz <= 4; ++gz)
        {
            if (gx == 0 && gz == 0) continue;
            char name[32];
            std::snprintf(name, sizeof(name), "Column_%d_%d", gx, gz);
            makeCaster(scene, name, columnMesh, litMat, Vec3(gx * kColumnSpacing, -colB.min.y, gz * kColumnSpacing));
        }
    }
    makeCaster(scene, "Athene", atheneMesh, litMat, Vec3(0.0f, -athB.min.y, 0.0f));

    GameObject* camGo = scene.create("Camera");
    Vec3 orbitTarget(0.0f, columnHeight * 0.35f, 0.0f);
    camGo->setPosition(orbitTarget + Vec3(0.0f, 700.0f, 1400.0f));
    camGo->lookAt(orbitTarget);
    CameraComponent* cam = camGo->addComponent<CameraComponent>();
    cam->setNearClip(1.0f);
    cam->setFarClip(4000.0f);
    camGo->addComponent<FreeFlyComponent>()->setMoveSpeed(600.0f);
    scene.setActiveCamera(cam);

    // ---- Cascaded shadow map - higher resolution than CSMSceneTest given
    // the much bigger world (2700-unit column field). ----
    CascadedShadowMap csm;
    if (!csm.create(/*resolution=*/2048, /*numCascades=*/4))
    {
        Log::error("CSShadowsDemo: CascadedShadowMap::create failed");
        return 1;
    }
    // Wider than the 0.15 default: adjacent cascades here can have quite
    // different world-texel sizes (hence different normalOffsetBias
    // magnitudes), so a receiver's sampled position isn't identically
    // registered between the two cascades being cross-faded - visible as a
    // seam/ghost right at the split with a narrow blend zone. Spreading the
    // fade over more depth hides the mismatch instead of concentrating it.
    csm.setBlendBandFraction(0.45f);

    bool rotateLight = true;
    float lightAngle = 55.0f;
    // Second, unshadowed fill light - matches the original Ogre ShadowsDemo's
    // "mLight" (movable, reddish point light orbiting the scene) alongside
    // the fixed/dim shadow-casting "mSunLight" (see Shadows.h lines
    // 224-263): here uLightDir/uLightColour is the shadowed key light and
    // this orbits independently as a warm fill.
    float fillLightAngle = 0.0f;
    const float kFillLightOrbitRadius = kColumnSpacing * 1.6f;
    const float kFillLightHeight = columnHeight * 0.6f;
    bool showCascadeDebug = false;
    // With CSM_FIT_SIMPLE (each cascade's Z range comes straight from the
    // frustum corners, no caster-box clipping to create gaps), a hard cut
    // shouldn't show the "hole" that made Concentric/Focused's hard cut
    // worse than their blend - test that combination as the new default
    // instead of assuming blend is still needed.
    bool disableBlend = true;
    // Concentric/Focused (Ogre-Next ports) showed a visible seam/ghost band
    // at every cascade split that neither bias tuning nor blend-band tuning
    // fixed - Simple (the plain LearnOpenGL-style tight frustum fit, now
    // texel-snapped) doesn't have it. Confirmed working; F7 still toggles
    // Focused in for comparison. Ogre-Next's Concentric fit was tried too
    // and dropped entirely (see FocusedShadowCameraSetup.cpp) - not in this
    // cycle at all anymore.
    Aurora::Scene::Scene::ShadowFitMode fitMode = Aurora::Scene::Scene::CSM_FIT_SIMPLE;
    const char* fitModeNames[2] = {"Simple", "Focused"};

    BatchRenderer hud;
    if (!hud.Init())
        return 1;
    hud.Resize(window.getWidth(), window.getHeight());

    Log::info("CSShadowsDemo: WASD+RMB fly, L: toggle light rotation, F5: cascade colour overlay, F6: toggle cascade blend, F7: cycle fit algorithm");

    Aurora::Timer timer;
    while (window.isOpen())
    {
        timer.tick();
        float dt = timer.getDeltaTime();

        window.pollEvents();
        if (window.isMinimized()) continue;

        if (Input::IsKeyPressed(KEY_L)) rotateLight = !rotateLight;
        if (Input::IsKeyPressed(KEY_F5)) showCascadeDebug = !showCascadeDebug;
        if (Input::IsKeyPressed(KEY_F6)) disableBlend = !disableBlend;
        if (Input::IsKeyPressed(KEY_F7))
        {
            fitMode = static_cast<Aurora::Scene::Scene::ShadowFitMode>((static_cast<int>(fitMode) + 1) % 2);
            Log::info("CSShadowsDemo: shadow fit mode = %s", fitModeNames[static_cast<int>(fitMode)]);
        }
        if (rotateLight) lightAngle += 6.0f * dt;
        fillLightAngle += 18.0f * dt;

        Vec3 lightDir = Vec3(std::cos(degToRad(lightAngle)) * 0.6f, -1.0f,
                              std::sin(degToRad(lightAngle)) * 0.6f).normalized();
        Vec3 fillLightPos(std::cos(degToRad(fillLightAngle)) * kFillLightOrbitRadius,
                           kFillLightHeight,
                           std::sin(degToRad(fillLightAngle)) * kFillLightOrbitRadius);
        const float kFillLightRange = kColumnSpacing * 3.0f;

        int width = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;
        float aspect = (float)width / (float)height;

        scene.update(dt);

        // Default lambda=0.95 (heavily logarithmic split distribution) makes
        // sense for a first-person camera where "near" means a few units
        // away; this demo's camera sits ~800 units up looking down at a
        // huge field, so its own "near" is already hundreds of units out -
        // a lower lambda (more uniform) gives cascade 0 a range that
        // actually matches what's near this camera instead of a sliver.
        scene.updateShadowMaps(rs, lightDir, csm, casterMat, aspect, /*lambda=*/0.45f, fitMode);

        rs.setShadowMap(&csm);
        rs.setRenderTarget(nullptr);
        rs.setViewport(0, 0, width, height);
        rs.setClearColor(0.5f, 0.6f, 0.75f, 1.0f);
        rs.resetFrameStats();
        rs.clear();

        float debugFlag = showCascadeDebug ? 1.0f : 0.0f;
        float disableBlendFlag = disableBlend ? 1.0f : 0.0f;

        litPass->getFragmentProgramParameters()->setNamedConstant("uColor", 0.7f, 0.66f, 0.6f);
        litPass->getFragmentProgramParameters()->setNamedConstant("uUseColorTex", 1.0f);
        litPass->getFragmentProgramParameters()->setNamedConstant("uLightDir", lightDir.x, lightDir.y, lightDir.z);
        litPass->getFragmentProgramParameters()->setNamedConstant("uLightColour", 1.0f, 0.95f, 0.85f);
        litPass->getFragmentProgramParameters()->setNamedConstant("uAmbient", 0.16f, 0.17f, 0.2f);
        litPass->getFragmentProgramParameters()->setNamedConstant("uFillLightPos", fillLightPos.x, fillLightPos.y, fillLightPos.z);
        litPass->getFragmentProgramParameters()->setNamedConstant("uFillLightColour", 0.5f, 0.3f, 0.1f);
        litPass->getFragmentProgramParameters()->setNamedConstant("uFillLightRange", kFillLightRange);
        litPass->getFragmentProgramParameters()->setNamedConstant("uDebugShowCascades", debugFlag);
        litPass->getFragmentProgramParameters()->setNamedConstant("uCsmDisableBlend", disableBlendFlag);

        groundPass->getFragmentProgramParameters()->setNamedConstant("uColor", 0.55f, 0.52f, 0.48f);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uUseColorTex", 1.0f);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uLightDir", lightDir.x, lightDir.y, lightDir.z);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uLightColour", 1.0f, 0.95f, 0.85f);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uAmbient", 0.16f, 0.17f, 0.2f);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uFillLightPos", fillLightPos.x, fillLightPos.y, fillLightPos.z);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uFillLightColour", 0.5f, 0.3f, 0.1f);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uFillLightRange", kFillLightRange);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uDebugShowCascades", debugFlag);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uCsmDisableBlend", disableBlendFlag);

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
        std::snprintf(line, sizeof(line), "FPS %.0f | drawcalls %zu | light %.0f (L: %s) | F5 cascades: %s | F6 blend: %s | F7 fit: %s",
            (dt > 0.0f) ? 1.0f / dt : 0.0f, fs.drawCalls, lightAngle, rotateLight ? "stop" : "start",
            showCascadeDebug ? "ON" : "off", disableBlend ? "OFF" : "on",
            fitModeNames[static_cast<int>(fitMode)]);
        hud.DrawText(5.0f, 10.0f, 16.0f, line);

        // Live split distances (view-space depth from the camera, same
        // units as the F5 colours) + camera distance to world origin, so
        // moving the camera can be correlated directly against exactly
        // where each cascade boundary/blend band actually falls.
        // char splitLine[160];
        // Vec3 camPos = camGo->getWorldPosition();
        // std::snprintf(splitLine, sizeof(splitLine),
        //     "splits: [%.0f, %.0f, %.0f, %.0f, %.0f] | camDistToOrigin: %.0f | blendBand: %.0f%%",
        //     csm.getSplitDepth(0), csm.getSplitDepth(1), csm.getSplitDepth(2),
        //     csm.getSplitDepth(3), csm.getSplitDepth(4),
        //     camPos.length(), csm.getBlendBandFraction() * 100.0f);
        // hud.DrawText(10.0f, 30.0f, 16.0f, splitLine);

        // // Each cascade's ACTUAL fitted Z depth range (light-space near/far
        // // of its ortho projection) - if this doesn't comfortably span every
        // // caster + receiver point relevant to that cascade, points beyond
        // // it fail the uv.z in-bounds check in shadow_csm.glsl and read as
        // // fully lit (a "hole"/clip in the shadow), which is what turning
        // // the camera appears to trigger.
        // char zLine[200];
        // std::snprintf(zLine, sizeof(zLine),
        //     "Z range: c0[%.0f,%.0f] c1[%.0f,%.0f] c2[%.0f,%.0f] c3[%.0f,%.0f]",
        //     csm.getCascadeNearClip(0), csm.getCascadeFarClip(0),
        //     csm.getCascadeNearClip(1), csm.getCascadeFarClip(1),
        //     csm.getCascadeNearClip(2), csm.getCascadeFarClip(2),
        //     csm.getCascadeNearClip(3), csm.getCascadeFarClip(3));
        // hud.DrawText(10.0f, 50.0f, 16.0f, zLine);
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
