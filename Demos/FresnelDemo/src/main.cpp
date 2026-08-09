/** ****************************************************************************
  FresnelDemo - planar water reflection/refraction, modeled directly on the
  real Ogre SDK "Fresnel" sample (tmp/Samples/Fresnel/include/Fresnel.h) using
  its real assets (assets/models/fresnel/: RomanBathUpper/Lower.mesh,
  Columns.mesh, RomanBath.material) plus our own ogrehead.mesh standing in
  for Fresnel.h's "Head" prop. No fish spline animation (explicitly out of
  scope for now).

  Same structure as Fresnel::preRenderTargetUpdate/postRenderTargetUpdate:
    - Water is hidden during both the reflection and refraction passes (it
      can't sample itself).
    - Surface props (UpperBath, Columns, Head) are hidden during the
      refraction pass only - refraction is meant to show what's visible
      *through* the water, not what's standing above it.
    - Submerged props (LowerBath) are hidden during the reflection pass
      only - a mirror doesn't show what's underwater.
    - The reflection pass uses CameraComponent::enableReflection() (mirrors
      Ogre's Frustum::enableReflection) so the camera itself renders mirrored
      across the water plane; Scene::render() needs no special-casing for it.
      Refraction uses the normal camera. Both write into their own RTT, which
      the water material (assets/shaders/fresnel.*) blends by a Fresnel
      (view-angle) term.

  Hold RMB to look, WASD to move.
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/RenderTexture.h"
#include "Aurora/Material.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Scene/Scene.h"
#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/Components/CameraComponent.h"
#include "Aurora/Scene/Components/FreeFlyComponent.h"
#include "Aurora/Scene/Components/MeshRenderer.h"
#include "Aurora/Scene/MeshManager.h"
#include "Aurora/Batch.h"
#include "Aurora/Platform/Device.h"
#include "Aurora/Platform/Input.h"

#include <cstdio>
#include <vector>

using namespace Aurora;
using namespace Aurora::Scene;

static const float kWaterHeight = 0.0f;

int main(int, char **)
{
    Platform::Device device;
    device.setDebugContext(true);
    if (!device.create("Aurora FresnelDemo", 1280, 720))
    {
        Log::error("Failed to create window");
        return 1;
    }
    RenderSystem &renderSystem = device.getRenderSystem();

    // Same camera start position as the real Fresnel.h::setupContent()
    // (mCameraNode->setPosition(-50, 125, 760)) - the RomanBath assets kept
    // their original Ogre-space coordinates through conversion (confirmed:
    // RomanBathLower's bounds are exactly [-350,350]x[-80,0]x[-650,650],
    // matching Fresnel.h's own 700x1300 water plane), so the real sample's
    // numbers carry over directly, no guessing.
    Aurora::Scene::Scene scene;
    GameObject *camGo = scene.create("Camera");
    camGo->setPosition(Vec3(-50.0f, 125.0f, 760.0f));
    camGo->lookAt(Vec3(0.0f, 50.0f, 0.0f));
    CameraComponent *camera = camGo->addComponent<CameraComponent>();
    camera->setNearClip(0.5f);
    camera->setFarClip(3000.0f);
    camGo->addComponent<FreeFlyComponent>()->setMoveSpeed(680.0f);
    scene.setActiveCamera(camera);

    // Fresnel.h does setSkyBox(true, "Examples/CloudyNoonSkyBox"); we have no
    // cubemap converted yet, so the procedural sky stands in - and being
    // sun-driven it also reacts to setSunHour(). Visible through the open roof
    // and, more to the point, in the water's reflection.
    scene.setSunHour(11.0f);
    scene.getSky().setProcedural();

#ifndef AURORA_ENGINE_ASSET_DIR
#define AURORA_ENGINE_ASSET_DIR "assets"
#endif
    FileSystem::getSingleton().addSearchPath(AURORA_ENGINE_ASSET_DIR);
    FileSystem::getSingleton().addSearchPath(std::string(AURORA_ENGINE_ASSET_DIR) + "/models");
    FileSystem::getSingleton().addSearchPath(std::string(AURORA_ENGINE_ASSET_DIR) + "/models/fresnel");

    MaterialManager &matMgr = MaterialManager::getSingleton();
    MeshManager &meshMgr = MeshManager::getSingleton();

    // One surface shader for every material in the scene; materials
    // carry no program name (see engine.plan).
    matMgr.setSurfaceProgram("shaders/default.vert", "shaders/default_caustic.frag");
    matMgr.registerProgramKind("fresnel", "shaders/fresnel.vert", "shaders/fresnel.frag");

 

    if (Mesh *upperBath = meshMgr.load("upperBath", "RomanBathUpper.mesh"))
    {
        GameObject *go = scene.create("UpperBath");
        go->addComponent<MeshRenderer>()->setMesh(upperBath);
    }
    else Log::error("Failed to load RomanBathUpper.mesh");

    if (Mesh *columns = meshMgr.load("columns", "Columns.mesh"))
    {
        GameObject *go = scene.create("Columns");
        go->addComponent<MeshRenderer>()->setMesh(columns);
    }
    else Log::error("Failed to load Columns.mesh");

 
    if (Mesh *ogreHead = meshMgr.load("ogrehead", "ogrehead.mesh"))
    {
        GameObject *go = scene.create("Head");
        go->setPosition(Vec3(-350.0f, 55.0f, 130.0f));
        go->setRotation(Quaternion::FromAxisAngle(Vec3(0.0f, 1.0f, 0.0f), ToRadians(90.0f)));
        go->addComponent<MeshRenderer>()->setMesh(ogreHead);
    }
    else Log::error("Failed to load ogrehead.mesh");

    if (Mesh *lowerBath = meshMgr.load("lowerBath", "RomanBathLower.mesh"))
    {
        GameObject *go = scene.create("LowerBath");
        go->addComponent<MeshRenderer>()->setMesh(lowerBath);
    }
    else Log::error("Failed to load RomanBathLower.mesh");

 
    std::vector<Texture *> causticFrames;
    TextureManager &texMgr = TextureManager::getSingleton();
    for (int i = 0; i < 32; ++i)
    {
        char path[64];
        snprintf(path, sizeof(path), "caustic_%d.png", i);
        Texture *tex = texMgr.createManual(path);
        if (tex->loadFromFile(path))
            causticFrames.push_back(tex);
        else
            Log::error("Failed to load %s", path);
    }
    if (Material *blueTile = matMgr.getByName("RomanBath/BlueTile"))
    {
        // Unit 2: the material's JSON already claims 0 (bluetile) and 1
        // (lightmap), matching RomanBath.material's three texture_units.
        Pass *pass = blueTile->getBestPass(Technique::SCHEME_FORWARD, false);
        pass->addTextureUnit(2, nullptr, "uCausticTex");
        pass->setTextureUnitAnimated(2, causticFrames, 5.0f);
    }
 
    Mesh *waterMesh = meshMgr.createPlane("fresnel_water", 700.0f, 1300.0f, 3.0f, 10, 10);
    GameObject *waterGo = scene.create("Water");
    waterGo->setPosition(Vec3(0.0f, kWaterHeight, 0.0f));
    MeshRenderer *waterRenderer = waterGo->addComponent<MeshRenderer>();
    waterRenderer->setMesh(waterMesh);

    Material *waterMat = matMgr.createFromProgram("WaterMaterial", "fresnel");
    if (!waterMat)
    {
        Log::error("Failed to create WaterMaterial (fresnel program)");
        return 1;
    }
    waterRenderer->setMaterial(waterMat);
    Pass *waterPass = waterMat->getBestPass(Technique::SCHEME_FORWARD, false);


    Texture *noiseTex = texMgr.createManual("waves2.png");
    if (!noiseTex->loadFromFile("waves2.png"))
        Log::error("Failed to load waves2.png (fresnel noise map)");
    noiseTex->setAddressMode(TAM_WRAP);
    waterPass->addTextureUnit(0, noiseTex, "uNoiseMap");
    waterPass->addTextureUnit(1, nullptr, "uReflectionTex");
    waterPass->addTextureUnit(2, nullptr, "uRefractionTex");
    waterPass->addTextureUnit(3, nullptr, "uRefractionDepth");

    // Soft shoreline needs the surface alpha-blended over the scene. A
    // blend-enabled pass also routes through the Scene's back-to-front
    // transparent queue (see Scene::queueEntry), so the water draws after
    // the opaque geometry it fades against.
    waterPass->setSceneBlending(SBF_SOURCE_ALPHA, SBF_ONE_MINUS_SOURCE_ALPHA);
    waterPass->setDepthWrite(false);
    // Visible from underneath too - the camera is free to go below the
    // surface, and a one-sided plane would simply vanish down there.
    waterPass->setCullingMode(CULL_NONE);

    // Exactly the values from Examples/FresnelReflectionRefraction
 
    waterPass->getVertexProgramParameters()->setNamedAutoConstant("uTime", ACT_TIME);
    waterPass->getVertexProgramParameters()->setNamedConstant("uTimeScale", 0.05f);
    waterPass->getVertexProgramParameters()->setNamedConstant("uScroll", 1.0f);
    waterPass->getVertexProgramParameters()->setNamedConstant("uScale", 1.0f);
    waterPass->getVertexProgramParameters()->setNamedConstant("uNoise", 1.0f);
    waterPass->getFragmentProgramParameters()->setNamedConstant("uFresnelBias", -0.1f);
    waterPass->getFragmentProgramParameters()->setNamedConstant("uFresnelScale", 1.8f);
    waterPass->getFragmentProgramParameters()->setNamedConstant("uFresnelPower", 8.0f);
    waterPass->getFragmentProgramParameters()->setNamedConstant("uNoiseScale", 0.05f);
    waterPass->getFragmentProgramParameters()->setNamedConstant("uTintColour", 0.0f, 0.05f, 0.05f);
    // Soft-shoreline params (not from Ogre - its Fresnel sample has a hard
    // water edge; this follows razor3d's WaterNode instead). uShoreFade is in
    // world units, sized for this scene: the pool is 80 units deep.
    waterPass->getFragmentProgramParameters()->setNamedConstant("uShoreFade", 12.0f);

    // Fresnel.h::setupWater(): TextureManager::createManual(..., 512, 512, ...)
    // for both the reflection and refraction render targets - fixed size,
    // not screen size.
    const int kRTSize = 512;
    RenderTexture *reflectionRT = new RenderTexture("fresnel_reflection", kRTSize, kRTSize, PF_R8G8B8A8, true);
    RenderTexture *refractionRT = new RenderTexture("fresnel_refraction", kRTSize, kRTSize, PF_R8G8B8A8, true);
    if (!reflectionRT->create() || !refractionRT->create())
    {
        Log::error("FresnelDemo: failed to create reflection/refraction render textures");
        return 1;
    }
    waterPass->setTextureUnitTexture(1, reflectionRT->getColourTexture());
    waterPass->setTextureUnitTexture(2, refractionRT->getColourTexture());
    waterPass->setTextureUnitTexture(3, refractionRT->getDepthTexture());
    // Must match the camera the refraction pass was rendered with, or
    // linearDepth() in the shader decodes to the wrong world distance.
    waterPass->getFragmentProgramParameters()->setNamedConstant("uCamNear", camera->getNearClip());
    waterPass->getFragmentProgramParameters()->setNamedConstant("uCamFar", camera->getFarClip());

    BatchRenderer batch;
    if (!batch.Init())
    {
        Log::error("BatchRenderer::Init failed");
        return 1;
    }
    batch.Resize(device.getWidth(), device.getHeight());

    float elapsedTime = 0.0f;

    while (device.isOpen())
    {
        device.update();
        float dt = device.getDeltaTime();
        if (device.isMinimized())
            continue;

        scene.update(dt);
        matMgr.updateAll(dt);

        // Time-of-day controls. The sun drives the sky AND the scene lighting
        // from one value, so this darkens both together.
        using namespace Aurora::Platform;
        if (Input::IsKeyDown(KEY_LEFT))  scene.setSunHour(scene.getSunHour() - dt * 3.0f + 24.0f);
        if (Input::IsKeyDown(KEY_RIGHT)) scene.setSunHour(scene.getSunHour() + dt * 3.0f);
        if (Input::IsKeyPressed(KEY_K))  scene.setSunHour(6.5f);   // sunrise
        if (Input::IsKeyPressed(KEY_L))  scene.setSunHour(12.0f);  // noon
        if (Input::IsKeyPressed(KEY_O))  scene.setSunHour(18.0f);  // sunset
        if (Input::IsKeyPressed(KEY_P))  scene.setSunHour(0.0f);   // midnight
        // Ogre's drawFirst: T toggles between drawing the sky before
        // everything (safe, full overdraw) and after the opaque queue
        // (depth-rejected, cheaper when the sky is mostly occluded).
        if (Input::IsKeyPressed(KEY_T))
            scene.getSky().setDrawFirst(!scene.getSky().getDrawFirst());
        elapsedTime += dt;
        renderSystem.setTime(elapsedTime);

        int width = device.getWidth();
        int height = device.getHeight();
        if (height <= 0)
            continue;
        float aspect = width / static_cast<float>(height);

        renderSystem.resetFrameStats();

        // Which side of the surface the camera is on inverts the whole
        // setup: from below, "reflection" is the underwater scene bounced
        // off the underside and "refraction" is the world above. Neither
        // Ogre's Fresnel sample nor razor3d's WaterNode covers this - they
        // both assume the camera stays above - so the sign flip here is
        // ours. Everything keyed off it stays consistent, instead of the
        // reflection inverting piecemeal as the camera crosses over.
        const bool above = camGo->getWorldPosition().y >= kWaterHeight;
        const float sideSign = above ? 1.0f : -1.0f;
        // Only the water hides itself. Fresnel.h also hides whole
        // "surface"/"submerged" entity lists per pass, but it has no clip
        // plane - and the two don't mix: RomanBathUpper is ONE object whose
        // pool sides continue below the waterline, so hiding it for the
        // refraction pass deletes the submerged half of those sides and
        // leaves a hole the water samples as clear colour (the bright fringe
        // right where the surface meets the stone). The clip plane cuts
        // per-fragment at the exact water line instead, which is what
        // geometry straddling the surface actually needs.

        // ---- Reflection pass: mirrored camera, water hidden ----
        renderSystem.setRenderTarget(reflectionRT);
        renderSystem.setViewport(0, 0, reflectionRT->getWidth(), reflectionRT->getHeight());
 
        renderSystem.setClearColor(0.05f, 0.06f, 0.08f, 1.0f);
        renderSystem.clear();
        waterGo->setVisible(false);
        camera->enableReflection(kWaterHeight);
        renderSystem.setClipPlane(Vec4(0.0f, sideSign, 0.0f, 0.6f - sideSign * kWaterHeight));
        scene.render(renderSystem, aspect);
        renderSystem.disableClipPlane();
        camera->disableReflection();

        // ---- Refraction pass: normal camera, water hidden ----
        renderSystem.setRenderTarget(refractionRT);
        renderSystem.setViewport(0, 0, refractionRT->getWidth(), refractionRT->getHeight());
        // Dark, near the water tint - this fills the gap past the far wall.
        renderSystem.setClearColor(0.02f, 0.06f, 0.07f, 1.0f);
        renderSystem.clear();
        renderSystem.setClipPlane(Vec4(0.0f, -sideSign, 0.0f, 0.5f + sideSign * kWaterHeight));
        scene.render(renderSystem, aspect);
        renderSystem.disableClipPlane();
        waterGo->setVisible(true);

        // ---- Main pass: screen, everything visible, water blends fresnel ----
        renderSystem.setRenderTarget(nullptr);
        renderSystem.setViewport(0, 0, width, height);
        renderSystem.setClearColor(0.05f, 0.06f, 0.08f, 1.0f);
        renderSystem.clear();
        scene.render(renderSystem, aspect);

        // ---- 2D: FPS HUD ----
        Mat4 ortho = Mat4::Ortho(0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, -1.0f, 1.0f);
        batch.SetProjection(ortho);
        batch.SetDepthTest(false);
        batch.SetDepthWrite(false);
        batch.SetBlend(true);
        batch.SetCullFace(false);
        batch.BeginFrame();
        batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
        char line1[160];
        snprintf(line1, sizeof(line1), "FPS: %d   hour %.1f   sky %s   [arrows/K,L,O,P] time  [T] draw order",
                 device.getFPS(), scene.getSunHour(),
                 scene.getSky().getDrawFirst() ? "first" : "last");
        batch.DrawText(10.0f, 10.0f, 16.0f, line1);
        // DEBUG: raw reflection/refraction RTT contents, to see what's
        // actually in them independent of the water shader's blend.
        batch.DrawTexture(reflectionRT->getColourTexture()->getHandle(), 10.0f, 40.0f, 200.0f, 200.0f);
        batch.DrawTexture(refractionRT->getColourTexture()->getHandle(), 220.0f, 40.0f, 200.0f, 200.0f);
        batch.EndFrame();
        batch.DrawRenderBatch();

        device.flip();
    }

    batch.Shutdown();
    reflectionRT->release();
    delete reflectionRT;
    refractionRT->release();
    delete refractionRT;
    MeshManager::getSingleton().removeAll();
    device.destroy();
    return 0;
}
