// Proves out Scene/GameObject/Component serialization (SceneSerializer):
// builds a small scene in code, saves it to assets/scenes/demo_scene.json,
// then builds a second, empty Scene and loads that same file into it - the
// scene actually rendered on screen is the one reconstructed from JSON, not
// the original one still sitting in memory.
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Batch.h"
#include "Aurora/Scene/Scene.h"
#include "Aurora/Scene/SceneSerializer.h"
#include "Aurora/Scene/MaterialSerializer.h"
#include "Aurora/Scene/MeshManager.h"
#include "Aurora/Scene/Components/MeshRenderer.h"
#include "Aurora/Scene/Components/CameraComponent.h"
#include "Aurora/Scene/Components/FreeFlyComponent.h"
#include "Aurora/Scene/Components/LightComponent.h"
#include "Aurora/Platform/Timer.h"
#include "SDLPlatformWindow.h"

#include <cstdio>

using namespace Aurora;
using namespace Aurora::Scene;

namespace
{

GameObject* makeInstance(Aurora::Scene::Scene& scene, const char* name, Mesh* mesh, Material* mat, const Vec3& pos)
{
    GameObject* go = scene.create(name);
    go->setPosition(pos);
    MeshRenderer* mr = go->addComponent<MeshRenderer>();
    mr->setMesh(mesh);
    mr->setMaterial(mat);
    go->setFlag(GOF_DEBUG_DRAW_BOUNDS, true);
    return go;
}

// Logs the whole tree so a round-trip through JSON is visible in the
// console, not just on screen.
void dumpRecursive(GameObject* go, int depth)
{
    Log::info("%*s- %s (components: %zu)", depth * 2, "", go->getName().c_str(), go->getComponents().size());
    for (GameObject* child : go->getChildren())
        dumpRecursive(child, depth + 1);
}

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("SceneSerializeDemo", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }

    FileSystem::getSingleton().addSearchPath("../assets");

    RenderSystem rs;
    if (!rs.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;
    rs.setClearColor(0.05f, 0.06f, 0.09f, 1.0f);

    // Materials/shaders are real assets, loaded through MaterialSerializer -
    // no shader string literals or hand-built Pass state in this demo.
    // MaterialSerializer::load() itself calls
    // GpuProgramManager::createProgramFromFile() per pass, so the GLSL
    // referenced by each .material.json is only ever read/compiled once
    // even though several materials below share the same program names.
    Material* groundMat = MaterialSerializer::load("../assets/materials/ground.material.json");
    Material* boxMat = MaterialSerializer::load("../assets/materials/base_red.material.json");
    Material* sphereMat = MaterialSerializer::load("../assets/materials/base_blue.material.json");
    Material* ogreSkinMat = MaterialSerializer::load("../assets/materials/ogre_skin.material.json");
    if (!groundMat || !boxMat || !sphereMat || !ogreSkinMat)
    {
        Log::error("SceneSerializeDemo: failed to load one or more materials");
        return 1;
    }

    MeshManager& meshMgr = MeshManager::getSingleton();
    Mesh* groundMesh = meshMgr.createPlane("ground", 30.0f, 30.0f, 4.0f);
    Mesh* boxMesh = meshMgr.createBox("box", 1.0f, 1.0f, 1.0f);
    Mesh* sphereMesh = meshMgr.createSphere("sphere", 0.75f);
    Mesh* ogreHeadMesh = meshMgr.load("ogrehead", "models/ogrehead.mesh");

    // --- Build the source scene in code ---
    Aurora::Scene::Scene sceneA;
    makeInstance(sceneA, "Ground", groundMesh, groundMat, Vec3(0.0f, 0.0f, 0.0f));
    makeInstance(sceneA, "Box1", boxMesh, boxMat, Vec3(-3.0f, 0.5f, 0.0f));
    makeInstance(sceneA, "Box2", boxMesh, boxMat, Vec3(3.0f, 0.5f, 0.0f));
    makeInstance(sceneA, "Sphere1", sphereMesh, sphereMat, Vec3(0.0f, 0.75f, -3.0f));

    // Proves the whole pipeline against a real, unauthored asset: the
    // vendored Ogre head mesh, its skin submesh textured via a material
    // loaded from ogre_skin.material.json (GreenSkin.jpg referenced there,
    // not in code).
    if (ogreHeadMesh)
    {
        GameObject* ogreHead = makeInstance(sceneA, "OgreHead", ogreHeadMesh, boxMat, Vec3(0.0f, 1.5f, 4.0f));
        ogreHead->setScale(Vec3(0.05f, 0.05f, 0.05f));
        MeshRenderer* mr = ogreHead->getComponent<MeshRenderer>();
        for (size_t i = 0; i < ogreHeadMesh->getSubMeshes().size(); ++i)
            mr->setMaterial(i, boxMat);
        if (ogreHeadMesh->getSubMeshes().size() > 1)
            mr->setMaterial(1, ogreSkinMat); // submesh 1 = skin
    }

    GameObject* lightGo = sceneA.create("Light");
    lightGo->setPosition(Vec3(6.0f, 9.0f, 6.0f));
    LightComponent* lightComp = lightGo->addComponent<LightComponent>();
    lightComp->getLight().setDiffuseColour(1.0f, 0.97f, 0.9f);

    GameObject* camGo = sceneA.create("Camera");
    camGo->setPosition(Vec3(0.0f, 5.0f, 12.0f));
    CameraComponent* camA = camGo->addComponent<CameraComponent>();
    camA->setFOV(65.0f);
    camGo->addComponent<FreeFlyComponent>();
    sceneA.setActiveCamera(camA);

    Log::info("SceneSerializeDemo: source scene (sceneA), built in code:");
    for (GameObject* go : sceneA.getRootObjects())
        dumpRecursive(go, 0);

    const std::string scenePath = "../assets/scenes/demo_scene.json";
    if (!SceneSerializer::save(sceneA, scenePath))
    {
        Log::error("SceneSerializeDemo: failed to save '%s'", scenePath.c_str());
        return 1;
    }
    Log::info("SceneSerializeDemo: saved '%s'", scenePath.c_str());

    // Also round-trips a Material itself (not just the scene graph) -
    // proves MaterialSerializer::save() writes back the same program/
    // texture file paths load() originally read, including the texture.
    const std::string matRoundtripPath = "../assets/materials/ogre_skin.roundtrip.material.json";
    if (!MaterialSerializer::save(*ogreSkinMat, matRoundtripPath))
        Log::error("SceneSerializeDemo: failed to save '%s'", matRoundtripPath.c_str());
    else
        Log::info("SceneSerializeDemo: saved '%s'", matRoundtripPath.c_str());

    // --- Load into a second, independent Scene ---
    Aurora::Scene::Scene sceneB;
    if (!SceneSerializer::load(sceneB, scenePath))
    {
        Log::error("SceneSerializeDemo: failed to load '%s'", scenePath.c_str());
        return 1;
    }
    Log::info("SceneSerializeDemo: reloaded scene (sceneB), from JSON:");
    for (GameObject* go : sceneB.getRootObjects())
        dumpRecursive(go, 0);

    // The loaded scene has its own CameraComponent/FreeFlyComponent - find
    // them and make sceneB's camera active, since this is the scene that
    // actually gets rendered from here on.
    GameObject* loadedCamGo = sceneB.findByName("Camera");
    if (!loadedCamGo)
    {
        Log::error("SceneSerializeDemo: reloaded scene has no 'Camera' object");
        return 1;
    }
    CameraComponent* camB = loadedCamGo->getComponent<CameraComponent>();
    sceneB.setActiveCamera(camB);

    BatchRenderer debugBatch;
    debugBatch.Init();
    sceneB.setDebugBatch(&debugBatch);
    sceneB.setShowGrid(true);
    sceneB.setGridSize(20, 1.0f);

    Log::info("SceneSerializeDemo: rendering the RELOADED scene. WASD to move, hold right mouse button to look");

    Timer timer;
    while (window.isOpen())
    {
        timer.tick();
        float dt = timer.getDeltaTime();

        window.pollEvents();
        if (window.isMinimized()) continue;

        int width = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;
        float aspect = (float)width / (float)height;

        sceneB.update(dt);

        rs.setViewport(0, 0, width, height);
        rs.clear();

        sceneB.render(rs, aspect);

        debugBatch.SetDefault3DState();
        sceneB.renderDebug(aspect);
        debugBatch.DrawRenderBatch();

        window.swapBuffers();
    }

    debugBatch.Shutdown();
    MaterialManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    rs.shutdown();
    window.destroy();
    return 0;
}
