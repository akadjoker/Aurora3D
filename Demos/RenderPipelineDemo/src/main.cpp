/** ****************************************************************************
  RenderPipelineDemo - minimal Devices/Scene smoke test: a free-fly camera,
  a BatchRenderer wireframe grid, and a few GameObjects (procedural cube,
  a converted MCF asset, two native .mesh assets) each with a MeshRenderer +
  MaterialManager::createFlatColor() material, drawn through Scene::render()
  like every other object the engine renders. Hold RMB to look, WASD to move.
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Material.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Scene/Scene.h"
#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/Components/CameraComponent.h"
#include "Aurora/Scene/Components/FreeFlyComponent.h"
#include "Aurora/Scene/Components/MeshRenderer.h"
#include "Aurora/Scene/MeshManager.h"
#include "Aurora/Scene/MaterialSerializer.h"
#include "Aurora/Batch.h"
#include "Aurora/Platform/Device.h"

#include <cstdio>

using namespace Aurora;
using namespace Aurora::Scene;

int main(int, char **)
{
    Platform::Device device;
    device.setDebugContext(true);
    if (!device.create("Aurora RenderPipelineDemo", 1280, 720))
    {
        Log::error("Failed to create window");
        return 1;
    }
    RenderSystem &renderSystem = device.getRenderSystem();

    Aurora::Scene::Scene scene;
    GameObject *camGo = scene.create("Camera");
    camGo->setPosition(Vec3(0.0f, 5.0f, 15.0f));
    camGo->lookAt(Vec3(0.0f, 0.0f, 0.0f));
    CameraComponent *camera = camGo->addComponent<CameraComponent>();
    camera->setNearClip(0.1f);
    camera->setFarClip(1000.0f);
    camGo->addComponent<FreeFlyComponent>()->setMoveSpeed(10.0f);
    scene.setActiveCamera(camera);

#ifndef AURORA_ENGINE_ASSET_DIR
#define AURORA_ENGINE_ASSET_DIR "assets"
#endif
    FileSystem::getSingleton().addSearchPath(AURORA_ENGINE_ASSET_DIR);
    FileSystem::getSingleton().addSearchPath(std::string(AURORA_ENGINE_ASSET_DIR) + "/models");
    FileSystem::getSingleton().addSearchPath(std::string(AURORA_ENGINE_ASSET_DIR) + "/models/nobiax_modular");

    MaterialManager &matMgr = MaterialManager::getSingleton();
    MeshManager &meshMgr = MeshManager::getSingleton();
 
    // One surface shader for every material in the scene; materials
    // carry no program name (see engine.plan).
    matMgr.setSurfaceProgram("shaders/default.vert", "shaders/default.frag");

    // Procedural cube, orange.
    Mesh *cubeMesh = meshMgr.createBox("demo_cube", 2.0f, 2.0f, 2.0f);
    GameObject *cubeGo = scene.create("Cube");
    cubeGo->setPosition(Vec3(-6.0f, 1.0f, 0.0f));
    MeshRenderer *cubeRenderer = cubeGo->addComponent<MeshRenderer>();
    cubeRenderer->setMesh(cubeMesh);
    cubeRenderer->setMaterial(matMgr.createFlatColor("CubeMaterial", Vec3(0.9f, 0.4f, 0.2f)));

 
 
    if (Mesh *ogreHead = meshMgr.load("ogrehead", "ogrehead.mesh"))
    {
        GameObject *go = scene.create("OgreHead");
        go->setPosition(Vec3(0.0f, 0.0f, 0.0f));
        go->setScale(Vec3(0.1f, 0.1f, 0.1f));
        MeshRenderer *r = go->addComponent<MeshRenderer>();
        r->setMesh(ogreHead);
    }
    else
    {
        Log::error("Failed to load ogrehead.mesh");
    }
 
    BatchRenderer batch;
    if (!batch.Init())
    {
        Log::error("BatchRenderer::Init failed");
        return 1;
    }
    batch.Resize(device.getWidth(), device.getHeight());

    while (device.isOpen())
    {
        device.update();
        float dt = device.getDeltaTime();
        if (device.isMinimized())
            continue;

        scene.update(dt);

        int width = device.getWidth();
        int height = device.getHeight();
        if (height <= 0)
            continue;
        float aspect = width / static_cast<float>(height);

        renderSystem.setViewport(0, 0, width, height);
        renderSystem.setClearColor(0.05f, 0.06f, 0.08f, 1.0f);
        renderSystem.resetFrameStats();
        renderSystem.clear();

        // ---- 3D: the Cube GameObject's MeshRenderer, via Scene::render() ----
        scene.render(renderSystem, aspect);

        // ---- 3D: wireframe grid at the camera's view/projection ----
        batch.SetProjection(camera->getProjectionMatrix(aspect) * camera->getViewMatrix());
        batch.SetDepthTest(true);
        batch.SetDepthWrite(true);
        batch.SetBlend(false);
        batch.SetCullFace(false);
        batch.BeginFrame();
        batch.SetColor((unsigned char)200, (unsigned char)200, (unsigned char)200, (unsigned char)255);
        batch.DrawWireGrid(0.0f, 20, 1.0f);
        batch.EndFrame();
        batch.DrawRenderBatch();

        // ---- 2D: FPS HUD ----
        Mat4 ortho = Mat4::Ortho(0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, -1.0f, 1.0f);
        batch.SetProjection(ortho);
        batch.SetDepthTest(false);
        batch.SetDepthWrite(false);
        batch.SetBlend(true);
        batch.SetCullFace(false);
        batch.BeginFrame();
        batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
        char line1[64];
        snprintf(line1, sizeof(line1), "FPS: %d", device.getFPS());
        batch.DrawText(10.0f, 10.0f, 16.0f, line1);
        batch.EndFrame();
        batch.DrawRenderBatch();

        device.flip();
    }

    batch.Shutdown();
    MeshManager::getSingleton().removeAll();
    device.destroy();
    return 0;
}
