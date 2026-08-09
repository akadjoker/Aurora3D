/** ****************************************************************************
  OceanDemo - the Ogre SDK "Ocean" sample (tmp/Samples/OceanDemo), which is
  NVIDIA's "Effective Water Simulation From Physical Models" (GPU Gems) water:
  two summed sine waves displace the surface, their derivatives build a tangent
  basis, and a 3-tap scrolling normal map reflects an environment cube map,
  blended against a shallow/deep water colour by a Fresnel term. Shaders are a
  port of Ocean2GLSL.vert/.frag; every parameter below is the real value from
  Ocean.material's Ocean2_Cg (tmp/Samples/Media/materials/scripts/Ocean.material).

  Unlike FresnelDemo there is no render-to-texture here: the reflection comes
  from a static cube map, not a mirrored camera - which is exactly why an open
  ocean can show the sky (and the sun) in it from any angle.

  The one substitution: Ocean.material names "morning.jpg" as its cube map and
  that file isn't in this Ogre media tree, so assets/models/ocean/morning_*.jpg
  are the glTF2_IBL "specular" environment faces instead.

  Hold RMB to look, WASD to move. SPACE toggles the light spin.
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
#include "Aurora/Scene/Components/LightComponent.h"
#include "Aurora/Scene/MeshManager.h"
#include "Aurora/Batch.h"
#include "Aurora/Platform/Device.h"
#include "Aurora/Platform/Input.h"

#include <cstdio>
#include <cmath>

using namespace Aurora;
using namespace Aurora::Scene;

int main(int, char **)
{
    Platform::Device device;
    device.setDebugContext(true);
    if (!device.create("Aurora OceanDemo", 1280, 720))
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
    FileSystem::getSingleton().addSearchPath(std::string(AURORA_ENGINE_ASSET_DIR) + "/models/ocean");

    Aurora::Scene::Scene scene;
    // OceanDemo.h: mCameraNode->translate(50, 0, 100); lookAt(0,0,0).
    GameObject *camGo = scene.create("Camera");
    camGo->setPosition(Vec3(50.0f, 0.0f, 100.0f));
    camGo->lookAt(Vec3(0.0f, 0.0f, 0.0f));
    CameraComponent *camera = camGo->addComponent<CameraComponent>();
    camera->setNearClip(0.5f);
    camera->setFarClip(5000.0f);
    camGo->addComponent<FreeFlyComponent>()->setMoveSpeed(120.0f);
    scene.setActiveCamera(camera);

    // setAmbientLight(0.3, 0.3, 0.3)
    scene.setAmbientColour(Vec3(0.3f, 0.3f, 0.3f));

    MaterialManager &matMgr = MaterialManager::getSingleton();
    MeshManager &meshMgr = MeshManager::getSingleton();
    TextureManager &texMgr = TextureManager::getSingleton();

    matMgr.registerProgramKind("ocean", "shaders/ocean.vert", "shaders/ocean.frag");

    // The environment cube, shared by the ocean's reflection and the sky -
    // "cubic_texture morning.jpg" in both Ocean2_Cg and the SkyBox material.
    Texture *envCube = texMgr.createManual("ocean_env_cube", TEX_TYPE_CUBE);
    if (!envCube->loadCubeFromFiles("morning.jpg"))
    {
        Log::error("OceanDemo: failed to load the morning_* cube map faces");
        return 1;
    }

    // setSkyBox(true, "SkyBox", 1000) - same cube the water reflects, so sky
    // and reflection can't disagree.
    scene.getSky().setSkyBox(envCube);
    // Nothing but the ocean is on screen, so most sky pixels survive to be
    // seen; drawing first avoids a pointless depth test per pixel.
    scene.getSky().setDrawFirst(true);

    // MeshManager::createPlane("OceanSurface", ..., 1000, 1000, 50, 50, true, 1, 1, 1)
    Mesh *oceanMesh = meshMgr.createPlane("OceanSurface", 1000.0f, 1000.0f, 1.0f, 50, 50);
    GameObject *oceanGo = scene.create("OceanSurface");
    MeshRenderer *oceanRenderer = oceanGo->addComponent<MeshRenderer>();
    oceanRenderer->setMesh(oceanMesh);

    Material *oceanMat = matMgr.createFromProgram("Ocean2", "ocean");
    if (!oceanMat)
    {
        Log::error("OceanDemo: failed to create the ocean material");
        return 1;
    }
    oceanRenderer->setMaterial(oceanMat);
    Pass *oceanPass = oceanMat->getBestPass(Technique::SCHEME_FORWARD, false);

    Texture *normalMap = texMgr.createManual("ocean_waves2");
    if (!normalMap->loadFromFile("waves2.png"))
        Log::error("OceanDemo: failed to load waves2.png");
    normalMap->setAddressMode(TAM_WRAP);
    oceanPass->addTextureUnit(0, normalMap, "uNormalMap");
    oceanPass->addTextureUnit(1, envCube, "uEnvMap");
    // The waves are geometry, so both faces of a trough can end up toward the
    // camera; culling either one punches holes in the surface.
    oceanPass->setCullingMode(CULL_NONE);

    // Ocean.material's Ocean2_Cg parameters, verbatim.
    GpuProgramParameters *vp = oceanPass->getVertexProgramParameters();
    vp->setNamedAutoConstant("uTime", ACT_TIME);
    vp->setNamedConstant("uBumpScale", 0.2f);
    // vec2 uniforms: the 3-float overload would issue glUniform3f and the
    // driver rejects it. The array form dispatches on the count instead.
    const float textureScale[2] = {25.0f, 26.0f};
    const float bumpSpeed[2] = {0.015f, 0.005f};
    vp->setNamedConstant("uTextureScale", textureScale, 2);
    vp->setNamedConstant("uBumpSpeed", bumpSpeed, 2);
    vp->setNamedConstant("uWaveFreq", 0.028f);
    vp->setNamedConstant("uWaveAmp", 1.8f);

    GpuProgramParameters *fp = oceanPass->getFragmentProgramParameters();
    fp->setNamedConstant("uDeepColor", 0.0f, 0.3f, 0.5f);
    fp->setNamedConstant("uShallowColor", 0.0f, 1.0f, 1.0f);
    fp->setNamedConstant("uReflectionColor", 0.95f, 1.0f, 1.0f);
    fp->setNamedConstant("uReflectionAmount", 1.0f);
    fp->setNamedConstant("uReflectionBlur", 0.0f);
    fp->setNamedConstant("uWaterAmount", 0.3f);
    fp->setNamedConstant("uFresnelPower", 5.0f);
    fp->setNamedConstant("uFresnelBias", 0.328f);
    fp->setNamedConstant("uHdrMultiplier", 0.471f);

    // One point light on a pivot, rotating 30 deg/s about X from a 35 deg
    // base - OceanDemo.h's mLightPivots/mLightSpeeds/mLightRotationAxes.
    GameObject *lightPivot = scene.create("LightPivot");
    GameObject *lightGo = scene.create("Light0", lightPivot);
    lightGo->setPosition(Vec3(0.0f, 400.0f, 0.0f));
    LightComponent *lightComp = lightGo->addComponent<LightComponent>();
    Light &light = lightComp->getLight();
    light.setType(LT_POINT);
    light.setDiffuseColour(0.6f, 0.6f, 0.6f);
    light.setSpecularColour(0.5f, 0.5f, 0.5f);

    BatchRenderer batch;
    if (!batch.Init())
    {
        Log::error("BatchRenderer::Init failed");
        return 1;
    }
    batch.Resize(device.getWidth(), device.getHeight());

    float elapsed = 0.0f;
    float lightAngle = 35.0f; // degrees, the pivot's base orientation
    bool spinLight = true;

    while (device.isOpen())
    {
        device.update();
        float dt = device.getDeltaTime();
        if (device.isMinimized())
            continue;

        scene.update(dt);

        // Ogre feeds this shader "time_0_x 100", i.e. seconds wrapped at 100 -
        // the waves only ever use it inside a sin(), so wrapping costs nothing
        // and keeps float precision from drifting over a long run.
        elapsed = std::fmod(elapsed + dt, 100.0f);
        renderSystem.setTime(elapsed);

        using namespace Aurora::Platform;
        if (Input::IsKeyPressed(KEY_SPACE)) spinLight = !spinLight;
        if (spinLight) lightAngle += dt * 30.0f; // mLightSpeeds[0]
        lightPivot->setRotation(Quaternion::FromAxisAngle(Vec3(1.0f, 0.0f, 0.0f),
                                                          ToRadians(lightAngle)));

        int width = device.getWidth();
        int height = device.getHeight();
        if (height <= 0)
            continue;
        float aspect = width / static_cast<float>(height);

        renderSystem.resetFrameStats();
        renderSystem.setRenderTarget(nullptr);
        renderSystem.setViewport(0, 0, width, height);
        renderSystem.setClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        renderSystem.clear();
        scene.render(renderSystem, aspect);

        Mat4 ortho = Mat4::Ortho(0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, -1.0f, 1.0f);
        batch.SetProjection(ortho);
        batch.SetDepthTest(false);
        batch.SetDepthWrite(false);
        batch.SetBlend(true);
        batch.SetCullFace(false);
        batch.BeginFrame();
        batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
        char line[128];
        snprintf(line, sizeof(line), "FPS: %d   [SPACE] spin light: %s",
                 device.getFPS(), spinLight ? "on" : "off");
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
