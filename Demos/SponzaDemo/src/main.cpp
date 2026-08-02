// SponzaDemo - real Wavefront .obj level (Crytek Sponza,
// assets/models/sponza/{sponza.obj,sponza.mtl}) through the same CSM
// pipeline as CSShadowsDemo, stress-testing the .obj loader
// (Scene/src/Loaders/WavefrontObjReader) and CSM/texturing against a big,
// multi-material real-world mesh instead of the small procedural/column
// scenes used so far.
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

#include <cmath>
#include <cstdio>
#include <unordered_map>
#include <vector>

using namespace Aurora;
using namespace Aurora::Scene;

namespace
{

// One created-on-demand Aurora Material per .obj material name, plus
// whether it actually got a diffuse texture (so the per-frame uniform
// upload loop below knows whether to flip uUseColorTex on for it).
struct SponzaMaterial
{
    Material* material = nullptr;
    Pass* pass = nullptr;
    bool hasTexture = false;
};

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("SponzaDemo - CSM on a real multi-material .obj level, WASD+RMB fly", 1280, 720, /*debugContext=*/true))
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

    GpuProgramManager& gpm = GpuProgramManager::getSingleton();
    if (!gpm.createProgramFromFile("csm_scene_vs", "shaders/csm_scene.vert", GpuProgram::VERTEX_PROGRAM) ||
        !gpm.createProgramFromFile("csm_scene_fs", "shaders/csm_scene.frag", GpuProgram::FRAGMENT_PROGRAM) ||
        !gpm.createProgramFromFile("shadow_caster_vs", "shaders/shadow_caster.vert", GpuProgram::VERTEX_PROGRAM) ||
        !gpm.createProgramFromFile("shadow_caster_fs", "shaders/shadow_caster.frag", GpuProgram::FRAGMENT_PROGRAM))
    {
        Log::error("SponzaDemo: failed to load shaders");
        return 1;
    }

    Material* casterMat = MaterialManager::getSingleton().create("SponzaCaster");
    Pass* casterPass = casterMat->createTechnique()->createPass();
    casterPass->setVertexProgram("shadow_caster_vs");
    casterPass->setFragmentProgram("shadow_caster_fs");
    casterPass->setDepthWrite(true);
    casterPass->setDepthCheck(true);
    casterPass->setCullingMode(CULL_NONE);

    // ---- Load the level + its .mtl-declared materials ----
    MeshManager& meshMgr = MeshManager::getSingleton();
    std::vector<ObjMaterialInfo> objMaterials;
    // splitByObject=false: measured on this scene, going from 25 submeshes
    // (merged by material) to 393 (one per source "o" object) took FPS from
    // ~45 to ~30 despite the finer culling granularity - per-draw-call CPU
    // overhead (state binds, uniform upload, the draw call itself) costs
    // more here than the extra culling saves, so fewer/bigger submeshes
    // wins for this scene/viewpoint. See WavefrontObjReader.h's
    // splitByObject comment for when the opposite trade-off is worth it.
    Mesh* sponzaMesh = meshMgr.load("sponza", "models/sponza/sponza.obj", &objMaterials, /*objSplitByObject=*/false);
    if (!sponzaMesh)
    {
        Log::error("SponzaDemo: failed to load models/sponza/sponza.obj");
        return 1;
    }
    Log::info("SponzaDemo: %zu submeshes, %zu .mtl materials", sponzaMesh->getSubMeshes().size(), objMaterials.size());

    std::unordered_map<std::string, const ObjMaterialInfo*> objMaterialByName;
    for (const ObjMaterialInfo& m : objMaterials)
        objMaterialByName[m.name] = &m;

    // Textures are shared by path (several .mtl materials reuse the same
    // diffuse map, e.g. every column variant), so cache by filename instead
    // of loading the same file once per material.
    std::unordered_map<std::string, Texture*> textureCache;
    auto loadTextureCached = [&](const std::string& relPath) -> Texture*
    {
        if (relPath.empty()) return nullptr;
        auto it = textureCache.find(relPath);
        if (it != textureCache.end()) return it->second;

        Texture* tex = TextureManager::getSingleton().createManual("Sponza_" + relPath);
        if (!tex->loadFromFile("models/sponza/textures/" + relPath))
        {
            Log::error("SponzaDemo: failed to load texture '%s'", relPath.c_str());
            textureCache[relPath] = nullptr;
            return nullptr;
        }
        textureCache[relPath] = tex;
        return tex;
    };

    // One Aurora Material per .obj material name that's actually used by a
    // submesh, built lazily the first time that name is seen.
    std::unordered_map<std::string, SponzaMaterial> materialsByName;
    auto getOrCreateMaterial = [&](const std::string& name) -> SponzaMaterial&
    {
        auto it = materialsByName.find(name);
        if (it != materialsByName.end()) return it->second;

        SponzaMaterial entry;
        entry.material = MaterialManager::getSingleton().create("Sponza_" + (name.empty() ? "Default" : name));
        entry.pass = entry.material->createTechnique()->createPass();
        entry.pass->setVertexProgram("csm_scene_vs");
        entry.pass->setFragmentProgram("csm_scene_fs");
        entry.pass->setDepthWrite(true);
        entry.pass->setDepthCheck(true);
        // Blender/Crytek exports aren't guaranteed to match Aurora's own
        // clockwise-front convention for procedural meshes - same reasoning
        // as column.mesh/athene.mesh in CSShadowsDemo.
        entry.pass->setCullingMode(CULL_NONE);
        entry.material->setCastShadows(true);

        auto mit = objMaterialByName.find(name);
        if (mit != objMaterialByName.end() && !mit->second->diffuseTexture.empty())
        {
            Texture* tex = loadTextureCached(mit->second->diffuseTexture);
            if (tex)
            {
                entry.pass->addTextureUnit(0, tex, "uColorTex");
                entry.hasTexture = true;
            }
        }

        auto inserted = materialsByName.emplace(name, entry);
        return inserted.first->second;
    };

    Aurora::Scene::Scene scene;
    // Real per-submesh frustum culling now lives in the engine itself
    // (Scene::queueEntry / Scene::renderShadowCastersRecursive both test
    // each submesh's own cached bounding box, not just the owning
    // GameObject's aggregate one) - Sponza loads as one normal GameObject
    // with one Mesh/MeshRenderer holding all 25 submeshes, same as any
    // other imported mesh (column.mesh/athene.mesh), no per-material
    // GameObject splitting needed to get culling to work.
    GameObject* sponzaGo = scene.create("Sponza");
    MeshRenderer* mr = sponzaGo->addComponent<MeshRenderer>();
    mr->setMesh(sponzaMesh);
    const std::vector<SubMesh*>& subMeshes = sponzaMesh->getSubMeshes();
    for (size_t i = 0; i < subMeshes.size(); ++i)
    {
        SponzaMaterial& sm = getOrCreateMaterial(subMeshes[i]->materialName);
        mr->setMaterial(i, sm.material);
        mr->setShadowCasterMaterial(i, casterMat);
    }

    // Groups the main pass's render queue by material before drawing, so
    // GL program/texture-unit switches happen in blocks of same-material
    // submeshes instead of once per submesh in whatever order the mesh
    // originally declared them - matters here specifically since Sponza's
    // 25 submeshes are NOT already grouped by material in file order.
    scene.setSortOpaque(true);

    BoundingBox bb = sponzaMesh->getBoundingBox();
    Vec3 bbCenter = (bb.min + bb.max) * 0.5f;
    Vec3 bbSize = bb.max - bb.min;
    float bbDiag = bbSize.length();
    Log::info("SponzaDemo: bounds (%.1f,%.1f,%.1f)-(%.1f,%.1f,%.1f), diagonal %.1f",
        bb.min.x, bb.min.y, bb.min.z, bb.max.x, bb.max.y, bb.max.z, bbDiag);

    GameObject* camGo = scene.create("Camera");
    camGo->setPosition(bbCenter + Vec3(bbSize.x * 0.35f, bbSize.y * 0.15f, 0.0f));
    camGo->lookAt(bbCenter);
    CameraComponent* cam = camGo->addComponent<CameraComponent>();
    cam->setNearClip(std::max(bbDiag * 0.001f, 0.1f));
    cam->setFarClip(bbDiag * 1.5f);
    camGo->addComponent<FreeFlyComponent>()->setMoveSpeed(bbDiag * 0.25f);
    scene.setActiveCamera(cam);

    // ---- CSM, sized to actually cover the level (not CSShadowsDemo's
    // fixed constants - Sponza's scale isn't known until after loading). ----
    CascadedShadowMap csm;
    if (!csm.create(/*resolution=*/2048, /*numCascades=*/4))
    {
        Log::error("SponzaDemo: CascadedShadowMap::create failed");
        return 1;
    }
    csm.setBlendBandFraction(0.45f);

    bool rotateLight = true;
    float lightAngle = 55.0f;
    bool showCascadeDebug = false;
    bool disableBlend = true;
    int pcfMode = 2; // 0=dynamic per-cascade box, 1=constant 5x5 box, 2=Horde3D 5-tap rotated disk
    const char* pcfModeNames[3] = {"dynamic-box", "constant-box", "horde3d-5tap"};
    Aurora::Scene::Scene::ShadowFitMode fitMode = Aurora::Scene::Scene::CSM_FIT_FOCUSED;
    const char* fitModeNames[2] = {"Simple", "Focused"};

    float fillLightAngle = 0.0f;
    const float kFillLightOrbitRadius = bbDiag * 0.3f;
    const float kFillLightHeight = bbCenter.y + bbSize.y * 0.3f;
    const float kFillLightRange = bbDiag * 0.6f;

    BatchRenderer hud;
    if (!hud.Init())
        return 1;
    hud.Resize(window.getWidth(), window.getHeight());

    Log::info("SponzaDemo: WASD+RMB fly, L: toggle light rotation, F5: cascade colour overlay, F6: toggle cascade blend, F7: cycle fit algorithm, F8: force constant-bound PCF kernel (perf A/B)");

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
            Log::info("SponzaDemo: shadow fit mode = %s", fitModeNames[static_cast<int>(fitMode)]);
        }
        if (Input::IsKeyPressed(KEY_F8))
        {
            pcfMode = (pcfMode + 1) % 3;
            Log::info("SponzaDemo: PCF mode = %s", pcfModeNames[pcfMode]);
        }
        if (rotateLight) lightAngle += 6.0f * dt;
        fillLightAngle += 18.0f * dt;

        Vec3 lightDir = Vec3(std::cos(degToRad(lightAngle)) * 0.6f, -1.0f,
                              std::sin(degToRad(lightAngle)) * 0.6f).normalized();
        Vec3 fillLightPos = bbCenter + Vec3(std::cos(degToRad(fillLightAngle)) * kFillLightOrbitRadius,
                                             kFillLightHeight - bbCenter.y,
                                             std::sin(degToRad(fillLightAngle)) * kFillLightOrbitRadius);

        int width = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;
        float aspect = (float)width / (float)height;

        scene.update(dt);
        scene.updateShadowMaps(rs, lightDir, csm, casterMat, aspect, /*lambda=*/0.6f, fitMode);

        rs.setShadowMap(&csm);
        rs.setRenderTarget(nullptr);
        rs.setViewport(0, 0, width, height);
        rs.setClearColor(0.5f, 0.6f, 0.75f, 1.0f);
        rs.resetFrameStats();
        rs.clear();

        float debugFlag = showCascadeDebug ? 1.0f : 0.0f;
        float disableBlendFlag = disableBlend ? 1.0f : 0.0f;
        float pcfModeFlag = (float)pcfMode;

        for (auto& kv : materialsByName)
        {
            SponzaMaterial& sm = kv.second;
            GpuProgramParameters* fp = sm.pass->getFragmentProgramParameters();
            fp->setNamedConstant("uColor", 0.75f, 0.73f, 0.7f);
            fp->setNamedConstant("uUseColorTex", sm.hasTexture ? 1.0f : 0.0f);
            fp->setNamedConstant("uLightDir", lightDir.x, lightDir.y, lightDir.z);
            fp->setNamedConstant("uLightColour", 1.0f, 0.95f, 0.85f);
            fp->setNamedConstant("uAmbient", 0.18f, 0.19f, 0.22f);
            fp->setNamedConstant("uFillLightPos", fillLightPos.x, fillLightPos.y, fillLightPos.z);
            fp->setNamedConstant("uFillLightColour", 0.5f, 0.3f, 0.1f);
            fp->setNamedConstant("uFillLightRange", kFillLightRange);
            fp->setNamedConstant("uDebugShowCascades", debugFlag);
            fp->setNamedConstant("uCsmDisableBlend", disableBlendFlag);
            fp->setNamedConstant("uCsmPcfMode", pcfModeFlag);
        }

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
        char line[220];
        RenderSystem::FrameStats fs = rs.getFrameStats();
        std::snprintf(line, sizeof(line), "FPS %.0f | drawcalls %zu | programs %zu | textures %zu | F5 cascades: %s | F6 blend: %s | F7 fit: %s | F8 PCF: %s",
            (dt > 0.0f) ? 1.0f / dt : 0.0f, fs.drawCalls, fs.programSwitches, fs.textureSwitches,
            showCascadeDebug ? "ON" : "off", disableBlend ? "OFF" : "on",
            fitModeNames[static_cast<int>(fitMode)],
            pcfModeNames[pcfMode]);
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
