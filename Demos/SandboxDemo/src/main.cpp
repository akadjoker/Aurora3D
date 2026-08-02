// SandboxDemo - modular-building scene test, laid out to match
// Learning-Game-AI-Programming-with-Lua's chapter_1_introduction Sandbox.lua
// (see SandboxUtilities.lua's SandboxUtilities.Objects table + Sandbox.lua's
// Sandbox_Initialize) as closely as this engine's asset pipeline allows:
// same ~34 nobiax_modular pieces, same relative grid layout, same directional
// light/ambient. Physics/mass from the original is dropped (no physics here
// yet) - this is purely a static-mesh-loading + placement + CSM stress test
// against a real multi-piece building kit instead of a handful of columns.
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
#include "Aurora/Scene/SkeletalMesh.h"
#include "Aurora/Scene/Components/MeshRenderer.h"
#include "Aurora/Scene/Components/SkeletalAnimatorComponent.h"
#include "Aurora/Scene/Components/BoneAttachment.h"
#include "Aurora/Scene/Components/CameraComponent.h"
#include "Aurora/Scene/Components/FreeFlyComponent.h"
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

// name, grid x, grid z - straight port of Sandbox.lua's
// SandboxUtilities_CreateObject calls (skipping the mass argument, no
// physics here). Grid units get multiplied by kGridSpacing below.
struct ModularPiece { const char* name; float gx; float gz; };
const ModularPiece kLayout[] = {
    // misc
    {"modular_block", -3, 0}, {"modular_cooling", -3, 3}, {"modular_roof", -2, -4},
    // brick
    {"modular_pillar_brick_3", -1, 0}, {"modular_pillar_brick_2", -1, 3}, {"modular_pillar_brick_1", -1, 6},
    {"modular_brick_door", 1, 0}, {"modular_brick_double_window", 4, 0},
    {"modular_brick_small_double_window", 7, 0}, {"modular_brick_small_window_1", 10, 0},
    {"modular_brick_window_1", 13, 0}, {"modular_brick_small_window_2", 16, 0}, {"modular_brick_window_2", 18, 0},
    {"modular_wall_brick_1", 1, -6}, {"modular_wall_brick_2", 4, -6}, {"modular_wall_brick_3", 6, -6},
    {"modular_wall_brick_4", 8, -6}, {"modular_wall_brick_5", 11, -6},
    // concrete
    {"modular_pillar_concrete_3", -2, 0}, {"modular_pillar_concrete_2", -2, 3}, {"modular_pillar_concrete_1", -2, 6},
    {"modular_concrete_door", 1, 3}, {"modular_concrete_double_window", 4, 3},
    {"modular_concrete_small_double_window", 7, 3}, {"modular_concrete_small_window_1", 10, 3},
    {"modular_concrete_window_1", 13, 3}, {"modular_concrete_small_window_2", 16, 3}, {"modular_concrete_window_2", 18, 3},
    {"modular_wall_concrete_1", 1, -3}, {"modular_wall_concrete_2", 4, -3}, {"modular_wall_concrete_3", 6, -3},
    {"modular_wall_concrete_4", 8, -3}, {"modular_wall_concrete_5", 11, -3},
    // metal
    {"modular_hangar_door", 1, 6},
};

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("SandboxDemo - modular building kit (WASD+RMB fly, L: toggle light rotation)", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }
    window.setVSync(true);

    FileSystem::getSingleton().addSearchPath("../assets");

    RenderSystem rs;
    if (!rs.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;

    GpuProgramManager& gpm = GpuProgramManager::getSingleton();
    if (!gpm.createProgramFromFile("csm_scene_vs", "shaders/csm_scene.vert", GpuProgram::VERTEX_PROGRAM) ||
        !gpm.createProgramFromFile("csm_scene_fs", "shaders/csm_scene.frag", GpuProgram::FRAGMENT_PROGRAM) ||
        !gpm.createProgramFromFile("shadow_caster_vs", "shaders/shadow_caster.vert", GpuProgram::VERTEX_PROGRAM) ||
        !gpm.createProgramFromFile("shadow_caster_fs", "shaders/shadow_caster.frag", GpuProgram::FRAGMENT_PROGRAM))
    {
        Log::error("SandboxDemo: failed to load shaders");
        return 1;
    }

 
    Texture* modularTex = TextureManager::getSingleton().createManual("ModularDiffuse");
    modularTex->loadFromFile("models/nobiax_modular/textures/modularDiffuse.png");
    Texture* modularNormalTex = TextureManager::getSingleton().createManual("ModularNormal");
    modularNormalTex->loadFromFile("models/nobiax_modular/textures/modularNormal.png");
    Texture* modularSpecTex = TextureManager::getSingleton().createManual("ModularSpecular");
    modularSpecTex->loadFromFile("models/nobiax_modular/textures/modularSpecular.png");

    Texture* groundTex = TextureManager::getSingleton().createManual("Ground2Diffuse");
    groundTex->loadFromFile("models/nobiax_modular/textures/ground2Diffuse.tga");
    Texture* groundNormalTex = TextureManager::getSingleton().createManual("Ground2Normal");
    groundNormalTex->loadFromFile("models/nobiax_modular/textures/ground2Normal.tga");
    Texture* groundSpecTex = TextureManager::getSingleton().createManual("Ground2Specular");
    groundSpecTex->loadFromFile("models/nobiax_modular/textures/ground2Specular.png");

    Material* modularMat = MaterialManager::getSingleton().create("ModularMaterial");
    Pass* modularPass = modularMat->createTechnique()->createPass();
    modularPass->setVertexProgram("csm_scene_vs");
    modularPass->setFragmentProgram("csm_scene_fs");
    modularPass->setDepthWrite(true);
    modularPass->setDepthCheck(true);
    modularPass->setCullingMode(CULL_CLOCKWISE);
    modularPass->addTextureUnit(0, modularTex, "uColorTex");
    modularPass->addTextureUnit(1, modularNormalTex, "uNormalTex");
    modularPass->addTextureUnit(2, modularSpecTex, "uSpecularTex");

    Material* groundMat = MaterialManager::getSingleton().create("Ground2Material");
    Pass* groundPass = groundMat->createTechnique()->createPass();
    groundPass->setVertexProgram("csm_scene_vs");
    groundPass->setFragmentProgram("csm_scene_fs");
    groundPass->setDepthWrite(true);
    groundPass->setDepthCheck(true);
    groundPass->setCullingMode(CULL_CLOCKWISE);
    groundPass->addTextureUnit(0, groundTex, "uColorTex");
    groundPass->addTextureUnit(1, groundNormalTex, "uNormalTex");
    groundPass->addTextureUnit(2, groundSpecTex, "uSpecularTex");
    groundMat->setCastShadows(false);

    Material* casterMat = MaterialManager::getSingleton().create("SandboxCaster");
    Pass* casterPass = casterMat->createTechnique()->createPass();
    casterPass->setVertexProgram("shadow_caster_vs");
    casterPass->setFragmentProgram("shadow_caster_fs");
    casterPass->setDepthWrite(true);
    casterPass->setDepthCheck(true);
    casterPass->setCullingMode(CULL_NONE);

 
    MeshManager& meshMgr = MeshManager::getSingleton();
    Aurora::Scene::Scene scene;

 
    float kGridSpacing = 199.0f;
    bool haveSpacing = false;
    int loaded = 0;

    for (const ModularPiece& piece : kLayout)
    {
        char path[256];
        std::snprintf(path, sizeof(path), "models/nobiax_modular/%s.mcf", piece.name);
        SkeletalMesh* skel = meshMgr.loadSkeletal(piece.name, path);
        if (!skel || !skel->getMesh())
        {
            Log::error("SandboxDemo: failed to load %s", path);
            continue;
        }
        ++loaded;

        BoundingBox b = skel->getMesh()->getBoundingBox();
        if (!haveSpacing)
        {
            float width = b.max.x - b.min.x;
            if (width > 0.01f) kGridSpacing = width;
            haveSpacing = true;
            Log::info("SandboxDemo: %s bounds (%.2f,%.2f,%.2f)-(%.2f,%.2f,%.2f), grid spacing = %.2f",
                piece.name, b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z, kGridSpacing);
        }

        // GameObject* go = scene.create(piece.name);
        // go->setPosition(Vec3(piece.gx * kGridSpacing, -b.min.y, piece.gz * kGridSpacing));
        // MeshRenderer* mr = go->addComponent<MeshRenderer>();
        // mr->setMesh(skel->getMesh());
        // mr->setMaterial(modularMat);
    }
    Log::info("SandboxDemo: loaded %d/%zu modular pieces", loaded, sizeof(kLayout) / sizeof(kLayout[0]));

 
    Mesh* groundMesh = meshMgr.createPlane("ground", 200.0f * kGridSpacing, 200.0f * kGridSpacing, 40.0f, 24, 24);
    {
        GameObject* groundGo = scene.create("Ground");
        MeshRenderer* mr = groundGo->addComponent<MeshRenderer>();
        mr->setMesh(groundMesh);
        mr->setMaterial(groundMat);
    }

    // ---- Sinbad (classic OGRE SDK sample, converted via OgreXMLConverter +
    // tools/convert_ogre.py - see that tool's own README on the pipeline).
    // Its .mesh.xml export carries no per-submesh material names (empty
    // "material=\"\"" attributes - a property of this specific exported
    // asset, not a convert_ogre.py bug: the material-resolution code added
    // there is verified working against Sinbad.material directly, there's
    // just no name in the mesh to look up), so submesh->texture assignment
    // here is a size-based guess like the soldier's was, matching Sinbad's
    // known 7 materials (Body/Teeth/Eyes -> sinbad_body.tga, Gold/Clothes/
    // Spikes -> sinbad_clothes.tga, Sheaths -> sinbad_sword.tga) against
    // submesh vertex counts (largest = Body, etc) - needs visual confirmation. ----
    Pass* sinbadBodyPass = nullptr;
    Pass* sinbadClothesPass = nullptr;
    Pass* sinbadSwordPass = nullptr;
    MeshRenderer* sinbadMrOuter = nullptr;
    Material* sinbadTexturedMats[7] = {};
    Material* sinbadDebugMatsOuter[7] = {};
    Pass* sinbadDebugPasses[7] = {};
    static const Vec3 kSinbadDebugColours[7] = {
        Vec3(1.0f, 0.2f, 0.2f), Vec3(0.2f, 1.0f, 0.2f), Vec3(0.2f, 0.4f, 1.0f),
        Vec3(1.0f, 1.0f, 0.2f), Vec3(1.0f, 0.2f, 1.0f), Vec3(0.2f, 1.0f, 1.0f),
        Vec3(1.0f, 0.6f, 0.2f),
    };
    SkeletalMesh* sinbadSkel = meshMgr.loadSkeletal("sinbad", "models/sinbad/sinbad.mcf");
    if (sinbadSkel && sinbadSkel->getMesh())
    {
        meshMgr.loadSkeletalClip(sinbadSkel, "models/sinbad/sinbad_IdleBase.mca");
        meshMgr.loadSkeletalClip(sinbadSkel, "models/sinbad/sinbad_IdleTop.mca");
        meshMgr.loadSkeletalClip(sinbadSkel, "models/sinbad/sinbad_Dance.mca");
        Log::info("SandboxDemo: sinbad loaded - %zu submesh(es), %d bone(s), %zu clip(s)",
            sinbadSkel->getMesh()->getSubMeshes().size(), sinbadSkel->getSkeleton().bone_count(),
            sinbadSkel->getClips().size());
        for (size_t si = 0; si < sinbadSkel->getMesh()->getSubMeshes().size(); ++si)
        {
            SubMesh* sm = sinbadSkel->getMesh()->getSubMeshes()[si];
            Log::info("  submesh[%zu] verts=%zu", si, sm->vertexData->vertexCount);
        }

        Texture* sinbadBodyTex = TextureManager::getSingleton().createManual("SinbadBody");
        if (!sinbadBodyTex->loadFromFile("models/sinbad/textures/sinbad_body.tga"))
        Log::error("SandboxDemo: failed to load sinbad_body.tga");
        Texture* sinbadClothesTex = TextureManager::getSingleton().createManual("SinbadClothes");
        if (!sinbadClothesTex->loadFromFile("models/sinbad/textures/sinbad_clothes.tga"))
        Log::error("SandboxDemo: failed to load sinbad_clothes.tga");
      //  TextureManager::getSingleton().set_flip_on_load(true); // OGRE's .tga exports are upside-down relative to our UV convention
        Texture* sinbadSwordTex = TextureManager::getSingleton().createManual("SinbadSwordTex");
        if (!sinbadSwordTex->loadFromFile("models/sinbad/textures/sinbad_sword.tga"))
            Log::error("SandboxDemo: failed to load sinbad_sword.tga");

        auto makeSinbadMat = [&](const char* name, Texture* tex) -> Material*
        {
            Material* mat = MaterialManager::getSingleton().create(name);
            Pass* p = mat->createTechnique()->createPass();
            p->setVertexProgram("csm_scene_vs");
            p->setFragmentProgram("csm_scene_fs");
            p->setDepthWrite(true);
            p->setDepthCheck(true);
            p->setCullingMode(CULL_CLOCKWISE);
            p->addTextureUnit(0, tex, "uColorTex");
            return mat;
        };
        Material* sinbadBodyMat = makeSinbadMat("SinbadBodyMaterial", sinbadBodyTex);
        Material* sinbadClothesMat = makeSinbadMat("SinbadClothesMaterial", sinbadClothesTex);
        Material* sinbadSwordMat = makeSinbadMat("SinbadSwordMaterial", sinbadSwordTex);
        sinbadBodyPass = sinbadBodyMat->getTechnique()->getPasses()[0];
        sinbadClothesPass = sinbadClothesMat->getTechnique()->getPasses()[0];
        sinbadSwordPass = sinbadSwordMat->getTechnique()->getPasses()[0];

        // Submesh-ID debug view (F2 toggles it): each submesh in its own
        // solid, distinct, untextured colour, so you can point at exactly
        // which index is the broken leg - and tell whether it's a wrong
        // TEXTURE guess (a clean leg silhouette, just the wrong flat colour)
        // or actual GEOMETRY corruption from the conversion (a torn/broken
        // shape even under a flat colour).
        for (int i = 0; i < 7; ++i)
        {
            char matName[32];
            std::snprintf(matName, sizeof(matName), "SinbadDebug_%d", i);
            Material* dm = MaterialManager::getSingleton().create(matName);
            Pass* dp = dm->createTechnique()->createPass();
            dp->setVertexProgram("csm_scene_vs");
            dp->setFragmentProgram("csm_scene_fs");
            dp->setDepthWrite(true);
            dp->setDepthCheck(true);
            dp->setCullingMode(CULL_CLOCKWISE);
            sinbadDebugMatsOuter[i] = dm;
            sinbadDebugPasses[i] = dp;
        }

        GameObject* sinbadGo = scene.create("Sinbad");
        sinbadGo->setPosition(Vec3(kGridSpacing * -6.0f, 5.0f, kGridSpacing * -3.0f));
        sinbadGo->setScale(Vec3(1,1,1));
        MeshRenderer* sinbadMr = sinbadGo->addComponent<MeshRenderer>();
        sinbadMr->setMesh(sinbadSkel->getMesh());
        // index -> guessed material, by descending vertex count: Body(1888),
        // Clothes(1533), Gold(688), Sheaths(583), Spikes(302), Teeth(288), Eyes(252)
        Material* sinbadSubmeshMats[7] = {
            sinbadBodyMat, sinbadBodyMat, sinbadSwordMat, sinbadClothesMat,
            sinbadClothesMat, sinbadBodyMat, sinbadClothesMat,
        };
        for (size_t si = 0; si < sinbadSkel->getMesh()->getSubMeshes().size() && si < 7; ++si)
        {
            sinbadMr->setMaterial(si, sinbadSubmeshMats[si]);
            sinbadTexturedMats[si] = sinbadSubmeshMats[si];
        }
        sinbadMrOuter = sinbadMr;
        SkeletalAnimatorComponent* sinbadAnimator = sinbadGo->addComponent<SkeletalAnimatorComponent>();
        sinbadAnimator->bind(sinbadSkel);
        sinbadAnimator->play("IdleBase");
        sinbadGo->setFlag(GOF_DEBUG_DRAW_SKELETON, true);

        // Sword - rigid prop (0 bone assigns in its own .mcf, see convert_ogre.py's
        // log), so no SkeletalAnimatorComponent of its own - just a static mesh
        // riding BoneAttachment on Sinbad's right-hand sword grip bone.
        SkeletalMesh* swordSkel = meshMgr.loadSkeletal("sword", "models/sinbad/sword.mcf");
        if (swordSkel && swordSkel->getMesh())
        {
            Material* swordMat = makeSinbadMat("SwordMaterial", sinbadSwordTex);
            GameObject* swordGo = scene.create("Sword", sinbadGo);
            MeshRenderer* swordMr = swordGo->addComponent<MeshRenderer>();
            swordMr->setMesh(swordSkel->getMesh());
            swordMr->setMaterial(swordMat);
            BoneAttachment* attach = swordGo->addComponent<BoneAttachment>();
            attach->bind(sinbadAnimator, "Handle.R");
        }
        else
        {
            Log::error("SandboxDemo: failed to load sword.mcf");
        }
    }
    else
    {
        Log::error("SandboxDemo: failed to load sinbad.mcf");
    }

    GameObject* camGo = scene.create("Camera");
    Vec3 orbitTarget(7.0f * kGridSpacing * 0.1f, kGridSpacing * 0.3f, 0.0f);
    camGo->setPosition(Vec3(7.0f, 5.0f, -18.0f) * kGridSpacing * 0.3f + Vec3(0.0f, kGridSpacing * 0.5f, 0.0f));
    camGo->lookAt(orbitTarget);
    CameraComponent* cam = camGo->addComponent<CameraComponent>();
    cam->setNearClip(0.15f);
 
    cam->setFarClip(kGridSpacing * 30.0f);
    camGo->addComponent<FreeFlyComponent>()->setMoveSpeed(kGridSpacing * 3.0f);
    scene.setActiveCamera(cam);

 
    scene.getSunLight().setDirection(Vec3(1.0f, -1.0f, 1.0f).normalized());
    scene.getSunLight().setDiffuseColour(1.0f, 0.85f, 0.6f); // (1.8,1.4,0.9) normalized-ish, clamped to [0,1]
    scene.setAmbientColour(Vec3(0.3f, 0.3f, 0.3f));

    CascadedShadowMap csm;
    if (!csm.create(/*resolution=*/2048, /*numCascades=*/4))
    {
        Log::error("SandboxDemo: CascadedShadowMap::create failed");
        return 1;
    }
    csm.setBlendBandFraction(0.45f);

    bool rotateLight = false;
    float lightAngle = 45.0f;
    // 0=off, 1=world-space normal, 2=raw tangent-space normal (see
    // csm_scene.frag's uDebugShowNormals comment) - F1 cycles through them.
    int normalDebugMode = 0;
    const char* normalDebugNames[3] = {"off", "world-space normal", "tangent-space normal"};
    bool sinbadSubmeshDebug = false;

    BatchRenderer hud;
    if (!hud.Init())
        return 1;
    hud.Resize(window.getWidth(), window.getHeight());
    scene.setDebugBatch(&hud);

    Log::info("SandboxDemo: WASD+RMB fly, L: toggle light rotation, F1: cycle normal-map debug view, F2: sinbad submesh-ID colour view");

    Aurora::Timer timer;
    while (window.isOpen())
    {
        timer.tick();
        float dt = timer.getDeltaTime();

        window.pollEvents();
        if (window.isMinimized()) continue;

        if (Input::IsKeyPressed(KEY_L)) rotateLight = !rotateLight;
        if (Input::IsKeyPressed(KEY_F1))
        {
            normalDebugMode = (normalDebugMode + 1) % 3;
            Log::info("SandboxDemo: normal debug view = %s", normalDebugNames[normalDebugMode]);
        }
        if (Input::IsKeyPressed(KEY_F2) && sinbadMrOuter)
        {
            sinbadSubmeshDebug = !sinbadSubmeshDebug;
            for (int i = 0; i < 7; ++i)
                sinbadMrOuter->setMaterial((size_t)i, sinbadSubmeshDebug ? sinbadDebugMatsOuter[i] : sinbadTexturedMats[i]);
            Log::info("SandboxDemo: sinbad submesh-ID debug view = %s (colours: 0=red 1=green 2=blue 3=yellow 4=magenta 5=cyan 6=orange)",
                sinbadSubmeshDebug ? "ON" : "off");
        }
        if (rotateLight) lightAngle += 6.0f * dt;

        Vec3 lightDir = Vec3(std::cos(degToRad(lightAngle)) * 0.6f, -1.0f,
                              std::sin(degToRad(lightAngle)) * 0.6f).normalized();
        scene.getSunLight().setDirection(lightDir);

        int width = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;
        float aspect = (float)width / (float)height;

        scene.update(dt);
        scene.updateShadowMaps(rs, csm, casterMat, aspect, /*lambda=*/0.75f, Aurora::Scene::Scene::CSM_FIT_FOCUSED);

        rs.setShadowMap(&csm);
        rs.setRenderTarget(nullptr);
        rs.setViewport(0, 0, width, height);
        rs.setClearColor(0.5f, 0.6f, 0.75f, 1.0f);
        rs.resetFrameStats();
        rs.clear();

        float normalDebugFlag = (float)normalDebugMode;
        modularPass->getFragmentProgramParameters()->setNamedConstant("uColor", 1.0f, 1.0f, 1.0f);
        modularPass->getFragmentProgramParameters()->setNamedConstant("uUseColorTex", 1.0f);
        modularPass->getFragmentProgramParameters()->setNamedConstant("uDebugShowNormals", normalDebugFlag);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uColor", 1.0f, 1.0f, 1.0f);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uUseColorTex", 1.0f);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uDebugShowNormals", normalDebugFlag);
        for (Pass* p : {sinbadBodyPass, sinbadClothesPass, sinbadSwordPass})
        {
            if (!p) continue;
            p->getFragmentProgramParameters()->setNamedConstant("uColor", 1.0f, 1.0f, 1.0f);
            p->getFragmentProgramParameters()->setNamedConstant("uUseColorTex", 1.0f);
            p->getFragmentProgramParameters()->setNamedConstant("uDebugShowNormals", normalDebugFlag);
        }
        for (int i = 0; i < 7; ++i)
        {
            Pass* p = sinbadDebugPasses[i];
            if (!p) continue;
            const Vec3& c = kSinbadDebugColours[i];
            p->getFragmentProgramParameters()->setNamedConstant("uColor", c.x, c.y, c.z);
            p->getFragmentProgramParameters()->setNamedConstant("uUseColorTex", 0.0f);
            p->getFragmentProgramParameters()->setNamedConstant("uDebugShowNormals", 0.0f);
        }

        scene.render(rs, aspect);
        rs.setShadowMap(nullptr);

        hud.SetDefault3DState();
        scene.renderDebug(aspect);
        hud.DrawRenderBatch();

        Mat4 ortho2D = Mat4::Ortho(0.0f, (float)width, (float)height, 0.0f, -1.0f, 1.0f);
        hud.Resize(width, height);
        hud.SetProjection(ortho2D);
        hud.SetDepthTest(false);
        hud.SetDepthWrite(false);
        hud.SetBlend(true);
        hud.SetCullFace(false);
        hud.BeginFrame();
        hud.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
        char line[128];
        RenderSystem::FrameStats fs = rs.getFrameStats();
        std::snprintf(line, sizeof(line), "FPS %.0f | drawcalls %zu | light %.0f (L: %s)",
            (dt > 0.0f) ? 1.0f / dt : 0.0f, fs.drawCalls, lightAngle, rotateLight ? "stop" : "start");
        hud.DrawText(5.0f, 10.0f, 16.0f, line);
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
