// Ogre's own Samples/Shadows scene (a grid of columns + an Athene
// centerpiece) rendered with GPU-extruded stencil shadow volumes, real
// materials/shaders loaded as assets (see assets/materials/*.json,
// assets/shaders/*), and frustum-culled via the Scene module.
//
// The whole ambient/stencil/lit multi-pass technique lives in
// Scene::renderShadowed() - this demo only builds the scene graph
// (GameObject + MeshRenderer + ShadowVolumeComponent), the light list, and
// the projection matrix, then calls it once per frame.
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Texture.h"
#include "Aurora/Light.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Batch.h"
#include "Aurora/Scene/Scene.h"
#include "Aurora/Scene/MaterialSerializer.h"
#include "Aurora/Scene/MeshManager.h"
#include "Aurora/Scene/Components/MeshRenderer.h"
#include "Aurora/Scene/Components/ShadowVolumeComponent.h"
#include "Aurora/Scene/Components/CameraComponent.h"
#include "Aurora/Scene/Components/FreeFlyComponent.h"
#include "Aurora/Scene/Components/LightComponent.h"
#include "Aurora/Platform/Timer.h"
#include "Aurora/Platform/Input.h"
#include "SDLPlatformWindow.h"

#include <cmath>
#include <cstdio>
#include <vector>

using namespace Aurora;
using namespace Aurora::Scene;

namespace
{

// Attaches a MeshRenderer (ambient + lit material on every submesh) and a
// ShadowVolumeComponent (so it casts) to a new GameObject.
GameObject* makeCaster(Aurora::Scene::Scene& scene, const char* name, Mesh* mesh,
                        Material* ambientMat, Material* litMat, const Vec3& pos)
{
    GameObject* go = scene.create(name);
    go->setPosition(pos);

    MeshRenderer* mr = go->addComponent<MeshRenderer>();
    mr->setMesh(mesh);
    mr->setMaterial(ambientMat);
    mr->setLitMaterial(litMat);

    go->addComponent<ShadowVolumeComponent>()->build();
    return go;
}

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("ShadowsDemo", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }

    FileSystem::getSingleton().addSearchPath("../assets");

    RenderSystem rs;
    if (!rs.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;

    // Paths are relative to the search path added above - MaterialSerializer
    // (and the shader/texture files it references) resolve through
    // FileSystem the same way meshMgr.load() below does.
    Material* shadowVolMat = MaterialSerializer::load("materials/shadow_volume.material.json");
    Material* rockwallAmbient = MaterialSerializer::load("materials/rockwall_ambient.material.json");
    Material* rockwallLit = MaterialSerializer::load("materials/rockwall_lit.material.json");
    Material* atheneAmbient = MaterialSerializer::load("materials/athene_ambient.material.json");
    Material* atheneLit = MaterialSerializer::load("materials/athene_lit.material.json");
    if (!shadowVolMat || !rockwallAmbient || !rockwallLit || !atheneAmbient || !atheneLit)
    {
        Log::error("ShadowsDemo: failed to load one or more materials");
        return 1;
    }

    MeshManager& meshMgr = MeshManager::getSingleton();
    Mesh* columnMesh = meshMgr.load("column", "models/column.mesh");
    Mesh* atheneMesh = meshMgr.load("athene", "models/athene.mesh");
    if (!columnMesh || !atheneMesh)
    {
        Log::error("ShadowsDemo: failed to load column.mesh/athene.mesh");
        return 1;
    }

    BoundingBox colB = columnMesh->getBoundingBox();
    BoundingBox athB = atheneMesh->getBoundingBox();
    Log::info("ShadowsDemo: column bounds (%.1f,%.1f,%.1f)-(%.1f,%.1f,%.1f)",
        colB.min.x, colB.min.y, colB.min.z, colB.max.x, colB.max.y, colB.max.z);
    Log::info("ShadowsDemo: athene bounds (%.1f,%.1f,%.1f)-(%.1f,%.1f,%.1f)",
        athB.min.x, athB.min.y, athB.min.z, athB.max.x, athB.max.y, athB.max.z);

    // Matches Ogre's own Samples/Shadows setupContent(): 300-unit column
    // grid spacing, ground plane sized to actually cover it (Ogre's is
    // 1500x1500), Athene at native scale (Ogre only translates it down,
    // never rescales it) - same asset, same numbers, not re-derived.
    const float kColumnSpacing = 300.0f;
    const float columnHeight = colB.max.y - colB.min.y;

    Mesh* groundMesh = meshMgr.createPlane("ground", 1500.0f, 1500.0f, 40.0f);

    Aurora::Scene::Scene scene;

    // Ground - matches Ogre: the floor plane never casts a shadow.
    {
        GameObject* groundGo = scene.create("Ground");
        MeshRenderer* mr = groundGo->addComponent<MeshRenderer>();
        mr->setMesh(groundMesh);
        mr->setMaterial(rockwallAmbient);
        mr->setLitMaterial(rockwallLit);
    }

    // 5x5 column grid, centre skipped (Athene stands there instead).
    // Columns sit on the floor: shift up by -colB.min.y so their local
    // minimum Y lands at world Y=0.
    for (int gx = -2; gx <= 2; ++gx)
    {
        for (int gz = -2; gz <= 2; ++gz)
        {
            if (gx == 0 && gz == 0) continue;
            char name[32];
            std::snprintf(name, sizeof(name), "Column_%d_%d", gx, gz);
            makeCaster(scene, name, columnMesh, rockwallAmbient, rockwallLit,
                       Vec3(gx * kColumnSpacing, -colB.min.y, gz * kColumnSpacing));
        }
    }

 
    makeCaster(scene, "Athene", atheneMesh, atheneAmbient, atheneLit,
               Vec3(0.0f, -athB.min.y, 0.0f));

 
    GameObject* fixedLightGo = scene.create("FixedLight");
    fixedLightGo->setPosition(Vec3(kColumnSpacing * 2.0f, columnHeight * 2.0f, -kColumnSpacing * 2.0f));
    LightComponent* fixedLightComp = fixedLightGo->addComponent<LightComponent>();
    fixedLightComp->getLight().setDiffuseColour(0.55f, 0.5f, 0.45f);
    fixedLightComp->getLight().setAttenuation(4000.0f, 1.0f, 0.0f, 0.0f);

    GameObject* orbitLightGo = scene.create("OrbitLight");
    LightComponent* orbitLightComp = orbitLightGo->addComponent<LightComponent>();
    orbitLightComp->getLight().setDiffuseColour(0.9f, 0.85f, 0.7f);
    orbitLightComp->getLight().setAttenuation(4000.0f, 1.0f, 0.0f, 0.0f);

 
    GameObject* camGo = scene.create("Camera");
    Vec3 orbitTarget(0.0f, columnHeight * 0.35f, 0.0f);
    Vec3 orbitOffset(0.0f, sinf(3.14159265f * 0.25f) * 400.0f, cosf(3.14159265f * 0.25f) * 400.0f);
    camGo->setPosition(orbitTarget + orbitOffset);
    camGo->lookAt(orbitTarget);
    CameraComponent* cam = camGo->addComponent<CameraComponent>();
 
    cam->setNearClip(0.1f);
    cam->setFarClip(20000.0f);
    camGo->addComponent<FreeFlyComponent>()->setMoveSpeed(250.0f);
    scene.setActiveCamera(cam);

    bool useZFail = true; // safe default: correct even with the camera inside a volume
    bool paused = false;
    float time = 0.0f;

    BatchRenderer hud;
    if (!hud.Init())
        return 1;
    hud.Resize(window.getWidth(), window.getHeight());

    Log::info("ShadowsDemo: WASD move, RMB look. Z=zpass/zfail  SPACE=pause light");
    Log::info("ShadowsDemo: 1=toggle AMBIENT pass  2=toggle STENCIL pass  3=toggle LIT pass  0=all passes on");

    Aurora::Timer timer;
    while (window.isOpen())
    {
        timer.tick();
        float dt = timer.getDeltaTime();

        window.pollEvents();
        if (window.isMinimized()) continue;
        if (Input::IsKeyPressed(KEY_Z)) useZFail = !useZFail;
        if (Input::IsKeyPressed(KEY_SPACE)) paused = !paused;

        // Isolate individual passes - the only reliable way to tell which
        // stage is producing the wrong pixels when the composite is wrong.
        uint32_t mask = scene.getShadowPassMask();
        if (Input::IsKeyPressed(KEY_ONE)) mask ^= Aurora::Scene::Scene::SHADOW_PASS_AMBIENT;
        if (Input::IsKeyPressed(KEY_TWO)) mask ^= Aurora::Scene::Scene::SHADOW_PASS_STENCIL;
        if (Input::IsKeyPressed(KEY_THREE)) mask ^= Aurora::Scene::Scene::SHADOW_PASS_LIT;
        if (Input::IsKeyPressed(KEY_FOUR)) mask = Aurora::Scene::Scene::SHADOW_PASS_ALL;
        scene.setShadowPassMask(mask);

        if (!paused) time += dt;

        int width = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;
        float aspect = (float)width / (float)height;

        scene.update(dt);

        // Moves the light's GameObject, not the Light itself - Scene syncs
        // Light::setPosition() from the owner's world transform each time
        // it collects lights (see Scene::collectShadowLightsRecursive()).
        orbitLightGo->setPosition(Vec3(cosf(time * 0.4f) * kColumnSpacing * 2.5f,
                                        columnHeight * (1.2f + 0.3f * sinf(time * 0.6f)),
                                        sinf(time * 0.4f) * kColumnSpacing * 2.5f));

        // Infinite-far projection: the GPU extrudes silhouette verts to
        // infinity (w=0 in sv.vert), which needs a far plane at infinity or
        // they get far-plane clipped (see Mat4::PerspectiveInfinite).
        Mat4 proj = Mat4::PerspectiveInfinite(cam->getFOV(), aspect, cam->getNearClip());
        Mat4 view = cam->getViewMatrix();

        rs.setRenderTarget(nullptr);
        rs.setViewport(0, 0, width, height);
        rs.setClearColor(0.5f, 0.6f, 0.75f, 1.0f);
        rs.resetFrameStats();

        scene.renderShadowed(rs, proj, view, shadowVolMat, useZFail);

        // --- HUD: per-pass draw counts, so a pass that silently drew
        // nothing (or drew when it shouldn't) is visible immediately ---
        const Aurora::Scene::Scene::ShadowStats& ss = scene.getShadowStats();
        RenderSystem::FrameStats fs = rs.getFrameStats();

        hud.Resize(width, height);
        Mat4 ortho2D = Mat4::Ortho(0.0f, (float)width, (float)height, 0.0f, -1.0f, 1.0f);
        hud.SetProjection(ortho2D);
        hud.SetDepthTest(false);
        hud.SetDepthWrite(false);
        hud.SetBlend(true);
        hud.SetCullFace(false);

        char line1[256];
        char line2[256];
        std::snprintf(line1, sizeof(line1),
            "FPS %.0f | lights %d | ambient %d  volumes %d  lit %d | drawcalls %zu",
            (dt > 0.0f) ? 1.0f / dt : 0.0f,
            ss.lights, ss.ambientDraws, ss.volumeDraws, ss.litDraws, fs.drawCalls);
        std::snprintf(line2, sizeof(line2),
            "[1]AMBIENT %s  [2]STENCIL %s  [3]LIT %s  [0]all   Z=%s",
            (mask & Aurora::Scene::Scene::SHADOW_PASS_AMBIENT) ? "on " : "OFF",
            (mask & Aurora::Scene::Scene::SHADOW_PASS_STENCIL) ? "on " : "OFF",
            (mask & Aurora::Scene::Scene::SHADOW_PASS_LIT) ? "on " : "OFF",
            useZFail ? "zfail" : "zpass");

        hud.SetColor(20, 20, 20, (unsigned char)200);
        hud.DrawRect(8.0f, 8.0f, (float)width - 16.0f, 44.0f, true);
        hud.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
        hud.DrawText(14.0f, 12.0f, 16.0f, line1);
        hud.DrawText(14.0f, 30.0f, 16.0f, line2);
        hud.DrawRenderBatch();

        window.swapBuffers();
    }

    hud.Shutdown();

    MaterialManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    TextureManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    rs.shutdown();
    window.destroy();
    return 0;
}
