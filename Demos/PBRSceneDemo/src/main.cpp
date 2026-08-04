/**
 * PBRSceneDemo - real-scene material/pipeline validation.
 * Loads Sponza's OBJ/MTL, generates missing tangents through MeshManager and
 * renders the same submesh/material queue through Forward or Deferred.
 */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/RenderPipeline.h"
#include "Aurora/RenderQueue.h"
#include "Aurora/Scene/MeshManager.h"
#include "Aurora/Scene/MaterialSerializer.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/RenderTexture.h"
#include "Aurora/PostProcess.h"
#include "Aurora/Texture.h"
#include "Aurora/Light.h"
#include "Aurora/Batch.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Platform/Input.h"
#include "Camera.h"
#include "CameraMan.h"
#include "SDLPlatformWindow.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

using namespace Aurora;
using namespace Aurora::Scene;
using Clock = std::chrono::steady_clock;

namespace
{
Texture* loadTexture(const std::string& relativeName)
{
    if (relativeName.empty()) return nullptr;
    const std::string path = "models/sponza/textures/" + relativeName;
    TextureManager& tm = TextureManager::getSingleton();
    Texture* texture = tm.getByName(path);
    if (texture) return texture;
    texture = tm.createManual(path);
    if (!texture->loadFromFile(path))
    {
        tm.remove(path);
        return nullptr;
    }
    return texture;
}

Material* buildMaterial(const ObjMaterialInfo& source, Pass* forwardTemplate,
                        Pass* gbufferTemplate)
{
    Material* material = MaterialManager::getSingleton().create("sponza/" + source.name);
    Technique* forwardTechnique = material->createTechnique(Technique::SCHEME_FORWARD, "Forward");
    Technique* gbufferTechnique = material->createTechnique(Technique::SCHEME_GBUFFER, "GBuffer");
    Pass* forward = forwardTechnique->createPass();
    Pass* gbuffer = gbufferTechnique->createPass();

    forward->setVertexProgram(forwardTemplate->getVertexProgramName());
    forward->setFragmentProgram(forwardTemplate->getFragmentProgramName());
    forward->setDepthWrite(true);
    forward->setDepthCheck(true);
    forward->setCullingMode(CULL_CLOCKWISE);
    gbuffer->setVertexProgram(gbufferTemplate->getVertexProgramName());
    gbuffer->setFragmentProgram(gbufferTemplate->getFragmentProgramName());
    gbuffer->setDepthWrite(true);
    gbuffer->setDepthCheck(true);
    gbuffer->setCullingMode(CULL_CLOCKWISE);

    for (size_t i = 0; i < AURORA_MAX_LIGHTS; ++i)
    {
        char name[40];
        std::snprintf(name, sizeof(name), "uLightPosition[%zu]", i);
        forward->getFragmentProgramParameters()->setNamedAutoConstant(name, ACT_LIGHT_POSITION, i);
        std::snprintf(name, sizeof(name), "uLightDiffuse[%zu]", i);
        forward->getFragmentProgramParameters()->setNamedAutoConstant(name, ACT_LIGHT_DIFFUSE_COLOUR, i);
        std::snprintf(name, sizeof(name), "uLightAttenuation[%zu]", i);
        forward->getFragmentProgramParameters()->setNamedAutoConstant(name, ACT_LIGHT_ATTENUATION, i);
    }
    forward->getFragmentProgramParameters()->setNamedAutoConstant("uLightCount", ACT_LIGHT_COUNT);

    GpuProgramParameters* fp = forward->getFragmentProgramParameters();
    GpuProgramParameters* gp = gbuffer->getFragmentProgramParameters();
    fp->setNamedConstant("uAlbedo", source.baseColor.x, source.baseColor.y, source.baseColor.z);
    gp->setNamedConstant("uAlbedo", source.baseColor.x, source.baseColor.y, source.baseColor.z);
    fp->setNamedConstant("uMetallic", source.metallic); gp->setNamedConstant("uMetallic", source.metallic);
    fp->setNamedConstant("uRoughness", source.roughness); gp->setNamedConstant("uRoughness", source.roughness);
    fp->setNamedConstant("uAO", 1.0f); gp->setNamedConstant("uAO", 1.0f);
    fp->setNamedConstant("uEmissive", 0.0f, 0.0f, 0.0f);
    gp->setNamedConstant("uEmissive", 0.0f, 0.0f, 0.0f);

    Texture* diffuse = loadTexture(source.diffuseTexture);
    Texture* normal = loadTexture(source.normalTexture);
    if (diffuse)
    {
        forward->addTextureUnit(0, diffuse, "uColorTex");
        gbuffer->addTextureUnit(0, diffuse, "uColorTex");
    }
    if (normal)
    {
        forward->addTextureUnit(1, normal, "uNormalTex");
        gbuffer->addTextureUnit(1, normal, "uNormalTex");
    }
    return material;
}

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("PBRSceneDemo - Sponza - T: Forward/Deferred", 1280, 720, true))
        return 1;

    RenderSystem rs;
    if (!rs.initialize(window.getWidth(), window.getHeight(), true)) return 1;

#ifndef AURORA_PBR_SCENE_ASSET_DIR
#define AURORA_PBR_SCENE_ASSET_DIR "assets"
#endif
#ifndef AURORA_PIPELINE_SHADER_DIR
#define AURORA_PIPELINE_SHADER_DIR "Demos/RenderPipelineDemo/shaders"
#endif
    FileSystem::getSingleton().addSearchPath(AURORA_PBR_SCENE_ASSET_DIR);
    FileSystem::getSingleton().addSearchPath(AURORA_PIPELINE_SHADER_DIR);

    GpuProgramManager& gpm = GpuProgramManager::getSingleton();
    if (!gpm.createProgramFromFile("scene_lit_vs", "lit.vert", GpuProgram::VERTEX_PROGRAM) ||
        !gpm.createProgramFromFile("scene_lit_fs", "lit.frag", GpuProgram::FRAGMENT_PROGRAM) ||
        !gpm.createProgramFromFile("scene_gbuffer_vs", "gbuffer.vert", GpuProgram::VERTEX_PROGRAM) ||
        !gpm.createProgramFromFile("scene_gbuffer_fs", "gbuffer.frag", GpuProgram::FRAGMENT_PROGRAM))
        return 1;

    Material forwardTemplateMaterial("forward_template");
    Pass* forwardTemplate = forwardTemplateMaterial.createTechnique()->createPass();
    forwardTemplate->setVertexProgram("scene_lit_vs");
    forwardTemplate->setFragmentProgram("scene_lit_fs");
    Material gbufferTemplateMaterial("gbuffer_template");
    Pass* gbufferTemplate = gbufferTemplateMaterial.createTechnique(Technique::SCHEME_GBUFFER)->createPass();
    gbufferTemplate->setVertexProgram("scene_gbuffer_vs");
    gbufferTemplate->setFragmentProgram("scene_gbuffer_fs");

    MeshManager& meshManager = MeshManager::getSingleton();
    const std::string cachedMeshPath = "models/sponza/sponza.mcf";
    const bool haveCachedMesh = FileSystem::getSingleton().exists(cachedMeshPath);
    Mesh* sponza = haveCachedMesh ?
        meshManager.load("pbr_sponza", cachedMeshPath) :
        meshManager.load("pbr_sponza", "models/sponza/sponza.obj", nullptr, true);
    if (!sponza)
    {
        Log::error("PBRSceneDemo: failed to load Sponza");
        return 1;
    }

    const std::vector<MeshMaterialInfo>& sourceMaterials = sponza->getMaterials();
    if (sourceMaterials.empty())
    {
        Log::error("PBRSceneDemo: mesh contains no material table");
        return 1;
    }

    std::map<std::string, Material*> materials = sponza->getMaterialBindings();
    if (materials.empty() && haveCachedMesh)
    {
        Log::error("PBRSceneDemo: cached MCF has no sponza.materials.json; delete the old MCF and reimport once");
        return 1;
    }
    if (materials.empty())
    {
        for (const ObjMaterialInfo& info : sourceMaterials)
        {
            Material* material = buildMaterial(info, forwardTemplate, gbufferTemplate);
            if (!material) continue;
            materials[info.name] = material;
            sponza->setMaterial(info.name, material);
        }
    }

    Log::info("PBRSceneDemo: %zu material slots, %zu attached materials",
              sourceMaterials.size(), materials.size());

    if (!haveCachedMesh)
    {
        const std::string outputMesh = std::string(AURORA_PBR_SCENE_ASSET_DIR) +
                                       "/" + cachedMeshPath;
        if (!meshManager.save(sponza, outputMesh))
            Log::warning("PBRSceneDemo: could not cache mesh and material library '%s'", outputMesh.c_str());
    }
    ObjMaterialInfo fallbackInfo;
    fallbackInfo.name = "fallback";
    Material* fallback = buildMaterial(fallbackInfo, forwardTemplate, gbufferTemplate);

    std::vector<Light*> lights;
    const Vec3 lightPositions[] = {
        Vec3(-900, 650, 0), Vec3(900, 650, 0), Vec3(0, 500, -700), Vec3(0, 500, 700)
    };
    const Vec3 lightColours[] = {
        Vec3(26, 15, 9), Vec3(9, 15, 26), Vec3(18, 12, 8), Vec3(8, 12, 18)
    };
    for (int i = 0; i < 4; ++i)
    {
        Light* light = new Light(LT_POINT);
        light->setPosition(lightPositions[i]);
        light->setDiffuseColour(lightColours[i].x, lightColours[i].y, lightColours[i].z);
        light->setAttenuation(1800.0f, 1.0f, 0.001f, 0.000004f);
        lights.push_back(light);
    }

    Camera camera;
    camera.setPosition(Vec3(0, 420, 900));
    camera.lookAt(Vec3(0, 350, 0));
    camera.setNearClip(1.0f);
    camera.setFarClip(6000.0f);
    CameraMan cameraMan(&camera);
    cameraMan.setMoveSpeed(350.0f);

    ForwardPipeline forward;
    DeferredPipeline deferred;
    deferred.setAmbientColour(Vec3(0.045f, 0.045f, 0.055f));
    RenderTexture* forwardTarget = nullptr;
    int targetWidth = 0, targetHeight = 0;
    PostProcessChain post;
    post.addEffect(new ToneMapEffect());
    bool useDeferred = true;

    BatchRenderer hud;
    if (!hud.Init()) return 1;
    Clock::time_point last = Clock::now();
    while (window.isOpen())
    {
        Clock::time_point now = Clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        window.pollEvents();
        if (window.isMinimized()) continue;
        cameraMan.update(dt, &window);
        if (Input::IsKeyPressed(KEY_T)) useDeferred = !useDeferred;

        int width = window.getWidth(), height = window.getHeight();
        if (height <= 0) continue;
        if (width != targetWidth || height != targetHeight)
        {
            RenderTexture* candidate = new RenderTexture("pbr_scene_forward", width, height,
                                                         PF_RGBA16F, true);
            if (!candidate->create() || !deferred.resize(width, height) || !post.resize(width, height))
                return 1;
            if (forwardTarget) { forwardTarget->release(); delete forwardTarget; }
            forwardTarget = candidate;
            targetWidth = width; targetHeight = height;
        }

        rs.setProjection(camera.getProjectionMatrix(width / static_cast<float>(height)));
        rs.setView(camera.getViewMatrix());
        RenderQueue queue;
        Light* const* lightData = lights.data();
        for (SubMesh* subMesh : sponza->getSubMeshes())
        {
            auto it = materials.find(subMesh->materialName);
            Material* material = it != materials.end() ? it->second : fallback;
            queue.addOpaque(subMesh, material, Mat4(), lightData,
                            std::min<int>(lights.size(), AURORA_MAX_LIGHTS));
        }

        Texture* colour = nullptr;
        Texture* depth = nullptr;
        if (useDeferred)
        {
            rs.clearLights();
            for (Light* light : lights) rs.addLight(light);
            deferred.render(rs, queue);
            colour = deferred.getColourTexture(); depth = deferred.getDepthTexture();
        }
        else
        {
            rs.setRenderTarget(forwardTarget);
            rs.setViewport(0, 0, width, height);
            rs.setClearColor(0.015f, 0.018f, 0.025f, 1.0f);
            rs.clear();
            forward.render(rs, queue);
            colour = forwardTarget->getColourTexture(); depth = forwardTarget->getDepthTexture();
        }
        post.render(rs, colour, depth, width, height);

        hud.Resize(width, height);
        hud.SetProjection(Mat4::Ortho(0, static_cast<float>(width), static_cast<float>(height), 0, -1, 1));
        hud.SetDepthTest(false); hud.SetDepthWrite(false); hud.SetBlend(true); hud.SetCullFace(false);
        hud.BeginFrame();
        hud.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
        char line[180];
        std::snprintf(line, sizeof(line), "Sponza | %s [T] | submeshes %zu | materials %zu",
                      useDeferred ? "DEFERRED" : "FORWARD",
                      sponza->getSubMeshes().size(), materials.size());
        hud.DrawText(10, 10, 16, line);
        hud.EndFrame(); hud.DrawRenderBatch();
        window.swapBuffers();
    }

    hud.Shutdown();
    if (forwardTarget) { forwardTarget->release(); delete forwardTarget; }
    rs.clearLights();
    for (Light* light : lights) delete light;
    MaterialManager::getSingleton().removeAll();
    TextureManager::getSingleton().removeAll();
    meshManager.removeAll();
    gpm.removeAll();
    RenderTextureManager::getSingleton().removeAll();
    rs.shutdown();
    window.destroy();
    return 0;
}
