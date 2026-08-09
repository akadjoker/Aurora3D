/** ****************************************************************************
  CharacterDemo - Sinbad (Ogre SDK) as a skinned, animated character.

  The point of this demo is that main() does almost nothing: the mesh comes
  from MCF v2.00 (material *names* only), and its real materials are resolved
  from the sibling sinbad.materials.json by MeshManager itself - transcribed
  from the real Sinbad.material. The old SandboxDemo had to hand-match "the
  known 7 materials" against slot names in demo code; that's gone.

  1..9 switch animation clip.
  Hold RMB to look, WASD to move.
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Material.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Scene/Scene.h"
#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/SkeletalMesh.h"
#include "Aurora/Scene/Components/CameraComponent.h"
#include "Aurora/Scene/Components/FreeFlyComponent.h"
#include "Aurora/Scene/Components/MeshRenderer.h"
#include "Aurora/Scene/Components/SkeletalAnimatorComponent.h"
#include "Aurora/Scene/MeshManager.h"
#include "Aurora/Scene/MaterialSerializer.h"
#include "Aurora/Scene/Components/LightComponent.h"
#include "Aurora/Batch.h"
#include "Aurora/Platform/Device.h"
#include "Aurora/Platform/Input.h"

#include <cstdio>
#include <vector>
#include <string>

using namespace Aurora;
using namespace Aurora::Scene;

int main(int, char **)
{
    Platform::Device device;
    device.setDebugContext(true);
    if (!device.create("Aurora CharacterDemo", 1280, 720))
    {
        Log::error("Failed to create window");
        return 1;
    }
    RenderSystem &renderSystem = device.getRenderSystem();

#ifndef AURORA_ENGINE_ASSET_DIR
#define AURORA_ENGINE_ASSET_DIR "assets"
#endif
    FileSystem::getSingleton().addSearchPath(AURORA_ENGINE_ASSET_DIR);
    FileSystem::getSingleton().addSearchPath(std::string(AURORA_ENGINE_ASSET_DIR) + "/models");
    FileSystem::getSingleton().addSearchPath(std::string(AURORA_ENGINE_ASSET_DIR) + "/models/sinbad");

    Aurora::Scene::Scene scene;
    GameObject *camGo = scene.create("Camera");
    camGo->setPosition(Vec3(0.0f, 8.0f, 20.0f));
    camGo->lookAt(Vec3(0.0f, 5.0f, 0.0f));
    CameraComponent *camera = camGo->addComponent<CameraComponent>();
    camera->setNearClip(0.1f);
    camera->setFarClip(500.0f);
    camGo->addComponent<FreeFlyComponent>()->setMoveSpeed(12.0f);
    scene.setActiveCamera(camera);

    // CharacterSample.h: setAmbientLight(0.3,0.3,0.3) plus one bright point
    // light above the scene at (-10, 40, 20) with white specular.
    scene.setSunHour(10.0f);
    scene.setAmbientColour(Vec3(0.3f, 0.3f, 0.3f));
    scene.getSky().setProcedural();

    MaterialManager &matMgr = MaterialManager::getSingleton();
    MeshManager &meshMgr = MeshManager::getSingleton();
    // Shared material library - the equivalent of Ogre's Examples.material.
    // Loading it registers every entry in MaterialManager by its own name, so
    // anything below can just ask for "Examples/Rockwall" the way
    // CharacterSample.h asks floor->setMaterialName("Examples/Rockwall").
    if (!MaterialSerializer::loadSimpleLibrary("materials/examples.materials.json"))
        Log::error("CharacterDemo: could not load the shared material library");

    // The point light from CharacterSample.h - the sun still drives the sky,
    // this is the one that actually keys the character.
    GameObject *lightGo = scene.create("KeyLight");
    lightGo->setPosition(Vec3(-10.0f, 40.0f, 20.0f));
    Light &keyLight = lightGo->addComponent<LightComponent>()->getLight();
    keyLight.setType(LT_POINT);
    keyLight.setDiffuseColour(1.0f, 1.0f, 1.0f);
    keyLight.setSpecularColour(1.0f, 1.0f, 1.0f);
    keyLight.setAttenuation(200.0f, 1.0f, 0.0f, 0.0f);

    SkeletalMesh *sinbad = meshMgr.loadSkeletal("sinbad", "sinbad/sinbad.mcf");
    if (!sinbad || !sinbad->getMesh())
    {
        Log::error("CharacterDemo: failed to load sinbad.mcf");
        return 1;
    }

    static const char *kClips[] = {
        "IdleBase", "IdleTop", "Dance", "RunBase", "RunTop",
        "JumpStart", "JumpLoop", "SliceHorizontal", "DrawSwords"
    };
    const int clipCount = (int)(sizeof(kClips) / sizeof(kClips[0]));
    for (int i = 0; i < clipCount; ++i)
        meshMgr.loadSkeletalClip(sinbad, std::string("sinbad/sinbad_") + kClips[i] + ".mca");

    Log::info("CharacterDemo: sinbad loaded - %zu submesh(es), %d bone(s), %zu clip(s)",
              sinbad->getMesh()->getSubMeshes().size(),
              sinbad->getSkeleton().bone_count(),
              sinbad->getClips().size());

    GameObject *sinbadGo = scene.create("Sinbad");
    // Sinbad's mesh is modelled around the origin (measured bounds: feet at
    // y = -4.97), so he has to be lifted to stand on the ground plane rather
    // than be buried to the waist in it.
    sinbadGo->setPosition(Vec3(0.0f, 4.97f, 0.0f));
    sinbadGo->addComponent<MeshRenderer>()->setMesh(sinbad->getMesh());
    sinbadGo->setPosition(Vec3(0.0f, 5.0f, 0.0f));
    SkeletalAnimatorComponent *animator = sinbadGo->addComponent<SkeletalAnimatorComponent>();
    animator->bind(sinbad);

    int currentClip = 0;
    animator->play(kClips[currentClip]);

    // Shadows: the entire setup. Scene owns the cascade map and the caster
    // material, runs the depth passes and binds the map around the main pass.
    scene.getShadows().enable(2048, 4);

    // CharacterSample.h: createPlane("floor", ..., 100, 100, 10, 10, true, 1,
    // 10, 10, UNIT_Z) with Examples/Rockwall, and it does NOT cast shadows -
    // a flat floor can only shadow itself, which just costs depth precision.
    Mesh *floorMesh = meshMgr.createPlane("floor", 100.0f, 100.0f, 10.0f, 10, 10);
    Material *floorMat = matMgr.getByName("Examples/Rockwall");
    if (floorMat)
        floorMat->setCastShadows(false);
    else
        Log::error("CharacterDemo: 'Examples/Rockwall' not found in the shared library");

    GameObject *floorGo = scene.create("Floor");
    MeshRenderer *floorRenderer = floorGo->addComponent<MeshRenderer>();
    floorRenderer->setMesh(floorMesh);
    floorRenderer->setMaterial(floorMat);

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

        using namespace Aurora::Platform;
        for (int i = 0; i < clipCount; ++i)
        {
            if (Input::IsKeyPressed((KeyCode)(KEY_ONE + i)))
            {
                currentClip = i;
                animator->play(kClips[currentClip]);
            }
        }

        // Both of these are pure context - same mesh, same material, same
        // shader. This is the "show me the animation with nothing in the way"
        // case, and it costs no asset edits.
        if (Input::IsKeyPressed(KEY_U))
            scene.setRenderMode(scene.getRenderMode() == Aurora::Scene::Scene::RM_LIT
                                    ? Aurora::Scene::Scene::RM_UNLIT
                                    : Aurora::Scene::Scene::RM_LIT);
        if (Input::IsKeyPressed(KEY_H))
        {
            if (scene.getShadows().isEnabled()) scene.getShadows().disable();
            else scene.getShadows().enable(2048, 4);
        }

        scene.update(dt);

        int width = device.getWidth();
        int height = device.getHeight();
        if (height <= 0)
            continue;

        renderSystem.resetFrameStats();
        renderSystem.setRenderTarget(nullptr);
        renderSystem.setViewport(0, 0, width, height);
        renderSystem.setClearColor(0.05f, 0.06f, 0.08f, 1.0f);
        renderSystem.clear();
        scene.render(renderSystem, width / static_cast<float>(height));
        

        Mat4 ortho = Mat4::Ortho(0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, -1.0f, 1.0f);
        batch.SetProjection(ortho);
        batch.SetDepthTest(false);
        batch.SetDepthWrite(false);
        batch.SetBlend(true);
        batch.SetCullFace(false);
        batch.BeginFrame();
        batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
        char line[160];
        snprintf(line, sizeof(line), "FPS: %d  clip [%d] %s  (1-%d)   [U] %s   [H] shadows %s",
                 device.getFPS(), currentClip + 1, kClips[currentClip], clipCount,
                 scene.getRenderMode() == Aurora::Scene::Scene::RM_UNLIT ? "unlit" : "lit",
                 scene.getShadows().isEnabled() ? "on" : "off");
        batch.DrawText(10.0f, 10.0f, 16.0f, line);
        batch.EndFrame();
        batch.DrawRenderBatch();

        device.flip();
    }

    batch.Shutdown();
    MeshManager::getSingleton().removeAll();
    device.destroy();
    return 0;
}
