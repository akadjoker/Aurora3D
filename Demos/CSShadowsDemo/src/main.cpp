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
#include "Aurora/Scene/Animation/Skeleton.h"
#include "Aurora/Scene/Animation/AnimationClip.h"
#include "Aurora/Scene/Animation/AnimationPlayer.h"
#include "Loaders/MCFReader.h"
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

 
    SkeletalMesh* robotSkel = meshMgr.loadSkeletal("robot", "models/robot/robot.mcf");
    if (!robotSkel || !robotSkel->getMesh())
    {
        Log::error("CSShadowsDemo: failed to load robot.mcf");
        return 1;
    }
    if (!meshMgr.loadSkeletalClip(robotSkel, "models/robot/robot_Walk.mca") ||
        !meshMgr.loadSkeletalClip(robotSkel, "models/robot/robot_Idle.mca") ||
        !meshMgr.loadSkeletalClip(robotSkel, "models/robot/robot_Slump.mca"))
        Log::error("CSShadowsDemo: failed to load robot animation clip(s)");
    Log::info("CSShadowsDemo: robot.mcf loaded - %zu submesh(es), %d bone(s), %zu clip(s)",
        robotSkel->getMesh()->getSubMeshes().size(), robotSkel->getSkeleton().bone_count(), robotSkel->getClips().size());
 
    Texture* robotTex = TextureManager::getSingleton().createManual("RobotSkin");
    if (!robotTex->loadFromFile("textures/r2skin.jpg"))
        Log::error("CSShadowsDemo: failed to load textures/r2skin.jpg");

    Material* robotMat = MaterialManager::getSingleton().create("RobotMaterial");
    Pass* robotPass = robotMat->createTechnique()->createPass();
    robotPass->setVertexProgram("csm_scene_vs");
    robotPass->setFragmentProgram("csm_scene_fs");
    robotPass->setDepthWrite(true);
    robotPass->setDepthCheck(true);
    robotPass->setCullingMode(CULL_CLOCKWISE);
    robotPass->addTextureUnit(0, robotTex, "uColorTex");
    Vec3 robotBaseColour(1.0f, 1.0f, 1.0f);
 
    const float kRobotScale = 4.0f;

 
    struct RobotSpawn { const char* name; Vec3 offset; const char* clip; };
    const RobotSpawn kRobots[3] = {
        {"Robot_Walk",  Vec3(kColumnSpacing * 1.5f, 0.0f, kColumnSpacing * 1.5f),  "Walk"},
        {"Robot_Idle",  Vec3(kColumnSpacing * 1.5f, 0.0f, kColumnSpacing * 0.5f),  "Idle"},
        {"Robot_Slump", Vec3(kColumnSpacing * 1.5f, 0.0f, kColumnSpacing * -0.5f), "Slump"},
    };
    GameObject* robotGos[3] = {};
    SkeletalAnimatorComponent* robotAnimators[3] = {};
    for (int i = 0; i < 3; ++i)
    {
        GameObject* go = scene.create(kRobots[i].name);
        go->setPosition(kRobots[i].offset);
        go->setScale(Vec3(kRobotScale, kRobotScale, kRobotScale));
        MeshRenderer* mr = go->addComponent<MeshRenderer>();
        mr->setMesh(robotSkel->getMesh());
        mr->setMaterial(robotMat);
        SkeletalAnimatorComponent* animator = go->addComponent<SkeletalAnimatorComponent>();
        animator->bind(robotSkel);
        animator->play(kRobots[i].clip);
        go->setFlag(GOF_DEBUG_DRAW_SKELETON, true);
        robotGos[i] = go;
        robotAnimators[i] = animator;
    }
    // F8 / the bone-attachment debug marker below still track the first
    // instance specifically - the other two just prove independent playback.
    GameObject* robotGo = robotGos[0];
    Vec3 robotWorldPos = kRobots[0].offset;
    SkeletalAnimatorComponent* robotAnimator = robotAnimators[0];
    bool robotWalking = true;

    // Leaf bone (no children - see robot.mcs's hierarchy, checked via
    // Demos/MCFTest) used as an "attach a weapon/prop to this bone" proof
    // of concept below: a real BoneAttachment component would do exactly
    // this every frame (read the bone's global matrix, use it as the
    // attached GameObject's world transform) instead of a raw debug draw.
    const int kAttachBoneIndex = 17;

    // ---- Soldier - a real multi-material rig (body/head/weapon, each with
    // diffuse+normal+specular) to stress-test CHUNK_MATS's sparse texture
    // list against something more complex than the robot's single untextured
    // material. Dump-only for now: log what the reader actually parsed out
    // before wiring real Materials per submesh. ----
    Pass* soldierHeadPass = nullptr;
    Pass* soldierBodyPass = nullptr;
    Pass* soldierWeaponPass = nullptr;
    SkeletalMesh* soldierSkel = meshMgr.loadSkeletal("soldier", "models/soldier/futuristic_soldier.mcf");
    if (soldierSkel && soldierSkel->getMesh())
    {
        meshMgr.loadSkeletalClip(soldierSkel, "models/soldier/futuristic_soldier_stand_idle_aim.mca");
        Log::info("CSShadowsDemo: soldier loaded - %zu submesh(es), %d bone(s), %zu material(s)",
            soldierSkel->getMesh()->getSubMeshes().size(), soldierSkel->getSkeleton().bone_count(),
            soldierSkel->getMaterials().size());
        for (size_t mi = 0; mi < soldierSkel->getMaterials().size(); ++mi)
        {
            const MCFMaterialInfo& m = soldierSkel->getMaterials()[mi];
            Log::info("  material[%zu] '%s' kind=%d baseColor=(%.2f,%.2f,%.2f) textures=%zu",
                mi, m.name.c_str(), (int)m.kind, m.baseColor.x, m.baseColor.y, m.baseColor.z, m.textures.size());
            for (const MCFMaterialTexture& t : m.textures)
                Log::info("    tex type=%d uvSet=%d scale=%.2f path='%s'", (int)t.type, (int)t.uvSet, t.scale, t.path.c_str());
        }
        for (int bi = 0; bi < soldierSkel->getSkeleton().bone_count(); ++bi)
            Log::info("  bone[%d] '%s' parent=%d", bi, soldierSkel->getSkeleton().bone(bi).name.c_str(), soldierSkel->getSkeleton().bone(bi).parent);
        for (size_t si = 0; si < soldierSkel->getMesh()->getSubMeshes().size(); ++si)
        {
            SubMesh* sm = soldierSkel->getMesh()->getSubMeshes()[si];
            Log::info("  submesh[%zu] material='%s' verts=%zu indices=%zu",
                si, sm->materialName.c_str(), sm->vertexData->vertexCount, sm->indexData->indexCount);
        }

 
        Texture* soldierHeadTex = TextureManager::getSingleton().createManual("SoldierHeadTex");
        soldierHeadTex->loadFromFile("models/soldier/textures/head_d.png");
        Texture* soldierBodyTex = TextureManager::getSingleton().createManual("SoldierBodyTex");
        soldierBodyTex->loadFromFile("models/soldier/textures/body_d.png");

        auto makeSoldierMat = [&](const char* name, Texture* tex) -> Material*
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
        Material* soldierHeadMat = makeSoldierMat("SoldierHeadMaterial", soldierHeadTex);
        Material* soldierBodyMat = makeSoldierMat("SoldierBodyMaterial", soldierBodyTex);
        soldierHeadPass = soldierHeadMat->getTechnique()->getPasses()[0];
        soldierBodyPass = soldierBodyMat->getTechnique()->getPasses()[0];

        const Vec3 soldierWorldPos(kColumnSpacing * -1.5f, 0.0f, kColumnSpacing * 1.5f);
        GameObject* soldierGo = scene.create("Soldier");
        soldierGo->setPosition(soldierWorldPos);
        soldierGo->setScale(Vec3(80.0f, 80.0f, 80.0f));
        MeshRenderer* soldierMr = soldierGo->addComponent<MeshRenderer>();
        soldierMr->setMesh(soldierSkel->getMesh());
        soldierMr->setMaterial(0, soldierHeadMat);
        soldierMr->setMaterial(1, soldierBodyMat);
        SkeletalAnimatorComponent* soldierAnimator = soldierGo->addComponent<SkeletalAnimatorComponent>();
        soldierAnimator->bind(soldierSkel);
        soldierAnimator->play("stand_idle_aim");
        soldierGo->setFlag(GOF_DEBUG_DRAW_SKELETON, true);

        // ---- Weapon - its own rig (moving parts: bolt/magazine/etc, see
        // soldier_weapon.mcs's own bones + clips), attached to the soldier's
        // right-hand bone (b_RightHand, index 42 - see the bone dump log)
        // via BoneAttachment. weaponGo is a CHILD of soldierGo so the
        // soldier's own world position/scale apply automatically - only the
        // hand bone's local pose needs setting each frame, which
        // BoneAttachment does. ----
        SkeletalMesh* weaponSkel = meshMgr.loadSkeletal("soldier_weapon", "models/soldier/soldier_weapon.mcf");
        if (weaponSkel && weaponSkel->getMesh())
        {
            meshMgr.loadSkeletalClip(weaponSkel, "models/soldier/soldier_weapon_smg_idle.mca");
            Log::info("CSShadowsDemo: soldier_weapon loaded - %zu submesh(es), %d bone(s)",
                weaponSkel->getMesh()->getSubMeshes().size(), weaponSkel->getSkeleton().bone_count());

            Texture* weaponTex = TextureManager::getSingleton().createManual("SoldierWeaponTex");
            weaponTex->loadFromFile("models/soldier/textures/weapon_d.png");
            Material* weaponMat = MaterialManager::getSingleton().create("SoldierWeaponMaterial");
            Pass* weaponPass = weaponMat->createTechnique()->createPass();
            weaponPass->setVertexProgram("csm_scene_vs");
            weaponPass->setFragmentProgram("csm_scene_fs");
            weaponPass->setDepthWrite(true);
            weaponPass->setDepthCheck(true);
            weaponPass->setCullingMode(CULL_CLOCKWISE);
            weaponPass->addTextureUnit(0, weaponTex, "uColorTex");
            soldierWeaponPass = weaponPass;

            GameObject* weaponGo = scene.create("SoldierWeapon", soldierGo);
            MeshRenderer* weaponMr = weaponGo->addComponent<MeshRenderer>();
            weaponMr->setMesh(weaponSkel->getMesh());
            weaponMr->setMaterial(weaponMat);
            SkeletalAnimatorComponent* weaponAnimator = weaponGo->addComponent<SkeletalAnimatorComponent>();
            weaponAnimator->bind(weaponSkel);
            weaponAnimator->play("smg_idle");
            BoneAttachment* attach = weaponGo->addComponent<BoneAttachment>();
            attach->bind(soldierAnimator, "b_RightHand");
        }
        else
        {
            Log::error("CSShadowsDemo: failed to load soldier_weapon.mcf");
        }
    }
    else
    {
        Log::error("CSShadowsDemo: failed to load futuristic_soldier.mcf");
    }

    GameObject* camGo = scene.create("Camera");
    Vec3 orbitTarget(0.0f, columnHeight * 0.35f, 0.0f);
    camGo->setPosition(orbitTarget + Vec3(0.0f, 700.0f, 1400.0f));
    camGo->lookAt(orbitTarget);
    CameraComponent* cam = camGo->addComponent<CameraComponent>();
    cam->setNearClip(1.0f);
    cam->setFarClip(4000.0f);
    camGo->addComponent<FreeFlyComponent>()->setMoveSpeed(600.0f);
    scene.setActiveCamera(cam);

    scene.getSunLight().setDiffuseColour(1.0f, 0.95f, 0.85f);
    scene.setAmbientColour(Vec3(0.16f, 0.17f, 0.2f));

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
    scene.setDebugBatch(&hud);

    Log::info("CSShadowsDemo: WASD+RMB fly, L: toggle light rotation, F5: cascade colour overlay, F6: toggle cascade blend, F7: cycle fit algorithm, F8: toggle robot Walk/Idle crossfade");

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
        if (Input::IsKeyPressed(KEY_F8))
        {
            robotWalking = !robotWalking;
            // cross_fade(), not play() - proves AnimationPlayer's blend
            // path (not just raw clip switching) inside a real running demo.
            robotAnimator->getPlayer().layer(0).cross_fade(robotWalking ? "Walk" : "Idle", 0.3f);
            Log::info("CSShadowsDemo: robot = %s", robotWalking ? "Walk" : "Idle");
        }
        if (rotateLight) lightAngle += 6.0f * dt;
        fillLightAngle += 18.0f * dt;

        Vec3 lightDir = Vec3(std::cos(degToRad(lightAngle)) * 0.6f, -1.0f,
                              std::sin(degToRad(lightAngle)) * 0.6f).normalized();
        scene.getSunLight().setDirection(lightDir);
        Vec3 fillLightPos(std::cos(degToRad(fillLightAngle)) * kFillLightOrbitRadius,
                           kFillLightHeight,
                           std::sin(degToRad(fillLightAngle)) * kFillLightOrbitRadius);
        const float kFillLightRange = kColumnSpacing * 3.0f;

        int width = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;
        float aspect = (float)width / (float)height;

        scene.update(dt); // also advances robotAnimator (SkeletalAnimatorComponent::onUpdate)

        // Default lambda=0.95 (heavily logarithmic split distribution) makes
        // sense for a first-person camera where "near" means a few units
        // away; this demo's camera sits ~800 units up looking down at a
        // huge field, so its own "near" is already hundreds of units out -
        // a lower lambda (more uniform) gives cascade 0 a range that
        // actually matches what's near this camera instead of a sliver.
        scene.updateShadowMaps(rs, csm, casterMat, aspect, /*lambda=*/0.45f, fitMode);

        rs.setShadowMap(&csm);
        rs.setRenderTarget(nullptr);
        rs.setViewport(0, 0, width, height);
        rs.setClearColor(0.5f, 0.6f, 0.75f, 1.0f);
        rs.resetFrameStats();
        rs.clear();

        float debugFlag = showCascadeDebug ? 1.0f : 0.0f;
        float disableBlendFlag = disableBlend ? 1.0f : 0.0f;

        // uLightDir/uLightColour/uAmbient no longer set here - RenderSystem
        // uploads them automatically from scene.getSunLight()/getAmbientColour()
        // (set once at startup below, animated via scene.getSunLight().setDirection()
        // above) whenever the bound program declares them.
        litPass->getFragmentProgramParameters()->setNamedConstant("uColor", 0.7f, 0.66f, 0.6f);
        litPass->getFragmentProgramParameters()->setNamedConstant("uUseColorTex", 1.0f);
        litPass->getFragmentProgramParameters()->setNamedConstant("uFillLightPos", fillLightPos.x, fillLightPos.y, fillLightPos.z);
        litPass->getFragmentProgramParameters()->setNamedConstant("uFillLightColour", 0.5f, 0.3f, 0.1f);
        litPass->getFragmentProgramParameters()->setNamedConstant("uFillLightRange", kFillLightRange);
        litPass->getFragmentProgramParameters()->setNamedConstant("uDebugShowCascades", debugFlag);
        litPass->getFragmentProgramParameters()->setNamedConstant("uCsmDisableBlend", disableBlendFlag);

        groundPass->getFragmentProgramParameters()->setNamedConstant("uColor", 0.55f, 0.52f, 0.48f);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uUseColorTex", 1.0f);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uFillLightPos", fillLightPos.x, fillLightPos.y, fillLightPos.z);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uFillLightColour", 0.5f, 0.3f, 0.1f);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uFillLightRange", kFillLightRange);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uDebugShowCascades", debugFlag);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uCsmDisableBlend", disableBlendFlag);

        robotPass->getFragmentProgramParameters()->setNamedConstant("uColor", robotBaseColour.x, robotBaseColour.y, robotBaseColour.z);
        robotPass->getFragmentProgramParameters()->setNamedConstant("uUseColorTex", 1.0f);
        robotPass->getFragmentProgramParameters()->setNamedConstant("uDebugShowCascades", debugFlag);
        robotPass->getFragmentProgramParameters()->setNamedConstant("uCsmDisableBlend", disableBlendFlag);

        if (soldierHeadPass && soldierBodyPass)
        {
            for (Pass* p : {soldierHeadPass, soldierBodyPass, soldierWeaponPass})
            {
                if (!p) continue;
                p->getFragmentProgramParameters()->setNamedConstant("uColor", 1.0f, 1.0f, 1.0f);
                p->getFragmentProgramParameters()->setNamedConstant("uUseColorTex", 1.0f);
                p->getFragmentProgramParameters()->setNamedConstant("uDebugShowCascades", debugFlag);
                p->getFragmentProgramParameters()->setNamedConstant("uCsmDisableBlend", disableBlendFlag);
            }
        }

        scene.render(rs, aspect);
        rs.setShadowMap(nullptr);

 
        {
            hud.SetDefault3DState();
            scene.renderDebug(aspect);

            const std::vector<Mat4>& robotGlobals = robotAnimator->getGlobals();
            if (kAttachBoneIndex < robotSkel->getSkeleton().bone_count())
            {
                Mat4 worldXform = Mat4::Translate(robotWorldPos) * Mat4::Scale(kRobotScale, kRobotScale, kRobotScale);
                Vec4 tip = worldXform * Vec4(robotGlobals[(size_t)kAttachBoneIndex].c[3][0],
                    robotGlobals[(size_t)kAttachBoneIndex].c[3][1], robotGlobals[(size_t)kAttachBoneIndex].c[3][2], 1.0f);
                hud.DrawAxis(tip.x, tip.y, tip.z, 20.0f);
            }
            hud.DrawRenderBatch();
        }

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
