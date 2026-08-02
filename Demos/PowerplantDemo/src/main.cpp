// PowerplantDemo - the other classic "critical mesh" stress test (UNC
// Powerplant, assets/models/powerplant/{Powerplant.obj,Powerplant.mtl}, ~114k
// faces/285 materials, no "o" objects so WavefrontObjReader's splitByObject
// degrades to material-only grouping automatically either way), through the
// same CSM pipeline as SponzaDemo - copied from that demo and pointed at a
// different mesh, per the user's own instruction, to compare perf/behaviour
// against a second big real-world scene instead of just Sponza.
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

struct PowerplantMaterial
{
    Material* material = nullptr;
    Pass* pass = nullptr;
    bool hasTexture = false;
};

// Powerplant.mtl's own map_Kd entries all say ".dds" (e.g. "wall_tex_a.dds")
// but the actual files under textures/ are ".png" - same mismatch the user
// flagged when this asset set was first found. Rather than hardcode one
// swap, try the name as given, then a small set of common alternate
// extensions, so this keeps working if some future asset drop mixes formats
// per-file instead of uniformly.
std::string stripExtension(const std::string& path)
{
    size_t dot = path.find_last_of('.');
    return dot == std::string::npos ? path : path.substr(0, dot);
}

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("PowerplantDemo - CSM on a second big multi-material .obj level, WASD+RMB fly", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }

    // No demo in this codebase ever called this, so the render loop ran
    // completely uncapped - the reported FPS is a raw instantaneous 1/dt
    // with nothing pacing frame delivery to the display's actual refresh,
    // which is the classic cause of an FPS counter (and, less visibly, the
    // actual frame timing) looking like it's constantly jumping around even
    // when average performance is fine.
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
        Log::error("PowerplantDemo: failed to load shaders");
        return 1;
    }

    Material* casterMat = MaterialManager::getSingleton().create("PowerplantCaster");
    Pass* casterPass = casterMat->createTechnique()->createPass();
    casterPass->setVertexProgram("shadow_caster_vs");
    casterPass->setFragmentProgram("shadow_caster_fs");
    casterPass->setDepthWrite(true);
    casterPass->setDepthCheck(true);
    casterPass->setCullingMode(CULL_NONE);

    // ---- Load the level + its .mtl-declared materials ----
    MeshManager& meshMgr = MeshManager::getSingleton();
    std::vector<ObjMaterialInfo> objMaterials;
    // Powerplant.obj has no "o" lines at all (checked directly), so
    // splitByObject=true would fall back to material-only grouping anyway -
    // pass false explicitly to match SponzaDemo's own measured-best choice
    // rather than imply there's a real per-object split available here.
    Mesh* plantMesh = meshMgr.load("powerplant", "models/powerplant/Powerplant.obj", &objMaterials, /*objSplitByObject=*/false);
    if (!plantMesh)
    {
        Log::error("PowerplantDemo: failed to load models/powerplant/Powerplant.obj");
        return 1;
    }
    Log::info("PowerplantDemo: %zu submeshes, %zu .mtl materials", plantMesh->getSubMeshes().size(), objMaterials.size());

    std::unordered_map<std::string, const ObjMaterialInfo*> objMaterialByName;
    for (const ObjMaterialInfo& m : objMaterials)
        objMaterialByName[m.name] = &m;

    std::unordered_map<std::string, Texture*> textureCache;
    auto loadTextureCached = [&](const std::string& relPath) -> Texture*
    {
        if (relPath.empty()) return nullptr;
        auto it = textureCache.find(relPath);
        if (it != textureCache.end()) return it->second;

        static const char* kAltExtensions[] = {"", ".png", ".tga", ".jpg"};
        std::string base = stripExtension(relPath);
        Texture* tex = nullptr;
        for (const char* ext : kAltExtensions)
        {
            std::string candidate = (ext[0] == '\0') ? relPath : (base + ext);
            std::string fullPath = "models/powerplant/textures/" + candidate;
            // Check existence first - loadFromFile() logs its own ERROR on a
            // miss, and every material here is expected to miss on its
            // literal .mtl-declared extension (.dds; actual files are
            // .png), so trying it unconditionally would spam one error pair
            // per material for a miss that's the normal case, not a real
            // problem.
            if (!FileSystem::getSingleton().exists(fullPath))
                continue;

            Texture* candidateTex = TextureManager::getSingleton().createManual("Powerplant_" + candidate);
            if (candidateTex->loadFromFile(fullPath))
            {
                tex = candidateTex;
                break;
            }
            TextureManager::getSingleton().remove("Powerplant_" + candidate);
        }

        if (!tex)
            Log::error("PowerplantDemo: failed to load texture '%s' (tried original + .png/.tga/.jpg)", relPath.c_str());
        textureCache[relPath] = tex;
        return tex;
    };

    std::unordered_map<std::string, PowerplantMaterial> materialsByName;
    auto getOrCreateMaterial = [&](const std::string& name) -> PowerplantMaterial&
    {
        auto it = materialsByName.find(name);
        if (it != materialsByName.end()) return it->second;

        PowerplantMaterial entry;
        entry.material = MaterialManager::getSingleton().create("Powerplant_" + (name.empty() ? "Default" : name));
        entry.pass = entry.material->createTechnique()->createPass();
        entry.pass->setVertexProgram("csm_scene_vs");
        entry.pass->setFragmentProgram("csm_scene_fs");
        entry.pass->setDepthWrite(true);
        entry.pass->setDepthCheck(true);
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
    GameObject* plantGo = scene.create("Powerplant");
    MeshRenderer* mr = plantGo->addComponent<MeshRenderer>();
    mr->setMesh(plantMesh);
    const std::vector<SubMesh*>& subMeshes = plantMesh->getSubMeshes();
    for (size_t i = 0; i < subMeshes.size(); ++i)
    {
        PowerplantMaterial& sm = getOrCreateMaterial(subMeshes[i]->materialName);
        mr->setMaterial(i, sm.material);
        mr->setShadowCasterMaterial(i, casterMat);
    }
    //scene.setSortOpaque(true);

    BoundingBox bb = plantMesh->getBoundingBox();
    Vec3 bbCenter = (bb.min + bb.max) * 0.5f;
    Vec3 bbSize = bb.max - bb.min;
    float bbDiag = bbSize.length();
    Log::info("PowerplantDemo: bounds (%.1f,%.1f,%.1f)-(%.1f,%.1f,%.1f), diagonal %.1f",
        bb.min.x, bb.min.y, bb.min.z, bb.max.x, bb.max.y, bb.max.z, bbDiag);

    GameObject* camGo = scene.create("Camera");
    camGo->setPosition(bbCenter + Vec3(bbSize.x * 0.35f, bbSize.y * 0.15f, 0.0f));
    camGo->lookAt(bbCenter);
    CameraComponent* cam = camGo->addComponent<CameraComponent>();
    cam->setNearClip(std::max(bbDiag * 0.001f, 0.1f));
    cam->setFarClip(bbDiag * 1.5f);
    camGo->addComponent<FreeFlyComponent>()->setMoveSpeed(bbDiag * 0.25f);
    scene.setActiveCamera(cam);

    CascadedShadowMap csm;
    if (!csm.create(/*resolution=*/2048, /*numCascades=*/4))
    {
        Log::error("PowerplantDemo: CascadedShadowMap::create failed");
        return 1;
    }
    csm.setBlendBandFraction(0.45f);

    bool rotateLight = false;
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

    Log::info("PowerplantDemo: WASD+RMB fly, L: toggle light rotation, F5: cascade colour overlay, F6: toggle cascade blend, F7: cycle fit algorithm, F8: force constant-bound PCF kernel (perf A/B)");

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
            Log::info("PowerplantDemo: shadow fit mode = %s", fitModeNames[static_cast<int>(fitMode)]);
        }
        if (Input::IsKeyPressed(KEY_F8))
        {
            pcfMode = (pcfMode + 1) % 3;
            Log::info("PowerplantDemo: PCF mode = %s", pcfModeNames[pcfMode]);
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
            PowerplantMaterial& sm = kv.second;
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
