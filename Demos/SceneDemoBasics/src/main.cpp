#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Texture.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Batch.h"
#include "Aurora/Scene/Scene.h"
#include "Aurora/Scene/MeshManager.h"
#include "Aurora/Scene/Components/MeshRenderer.h"
#include "Aurora/Scene/Components/CameraComponent.h"
#include "Aurora/Scene/Components/FreeFlyComponent.h"
#include "Aurora/Scene/Components/LightComponent.h"
#include "Aurora/Platform/Timer.h"
#include "SDLPlatformWindow.h"

#include <cmath>
#include <cstdio>
#include <vector>

using namespace Aurora;
using namespace Aurora::Scene;

namespace
{

const char* kVertexShader =
    "layout(location = 0) in vec3 aPos;\n"
    "layout(location = 1) in vec3 aNormal;\n"
    "layout(location = 3) in vec2 aTexCoord;\n"
    "uniform mat4 uModel;\n"
    "uniform mat4 uView;\n"
    "uniform mat4 uProj;\n"
    "out vec3 vWorldPos;\n"
    "out vec3 vNormal;\n"
    "void main()\n"
    "{\n"
    "    vec4 worldPos = uModel * vec4(aPos, 1.0);\n"
    "    vWorldPos = worldPos.xyz;\n"
    "    vNormal = mat3(transpose(inverse(uModel))) * aNormal;\n"
    "    gl_Position = uProj * uView * worldPos;\n"
    "}\n";

const char* kFragmentShader =
    "in vec3 vWorldPos;\n"
    "in vec3 vNormal;\n"
    "uniform vec3 uColor;\n"
    "uniform int uLightCount;\n"
    "uniform vec3 uLightPos;\n"
    "uniform vec3 uLightColor;\n"
    "out vec4 FragColor;\n"
    "void main()\n"
    "{\n"
    "    vec3 n = normalize(vNormal);\n"
    "    vec3 ambient = uColor * 0.15;\n"
    "    vec3 diffuse = vec3(0.0);\n"
    "    if (uLightCount > 0)\n"
    "    {\n"
    "        vec3 l = normalize(uLightPos - vWorldPos);\n"
    "        float ndl = max(dot(n, l), 0.0);\n"
    "        diffuse = uColor * uLightColor * ndl;\n"
    "    }\n"
    "    FragColor = vec4(ambient + diffuse, 1.0);\n"
    "}\n";

// --- Flat shader: solid colour, no lighting ---
const char* kFlatVertexShader =
    "layout(location = 0) in vec3 aPos;\n"
    "uniform mat4 uModel;\n"
    "uniform mat4 uView;\n"
    "uniform mat4 uProj;\n"
    "void main()\n"
    "{\n"
    "    gl_Position = uProj * uView * uModel * vec4(aPos, 1.0);\n"
    "}\n";

const char* kFlatFragmentShader =
    "uniform vec3 uColor;\n"
    "out vec4 FragColor;\n"
    "void main()\n"
    "{\n"
    "    FragColor = vec4(uColor, 1.0);\n"
    "}\n";

// --- Textured shader: lit like basic_vs/basic_fs, but modulated by a
// sampled texture instead of a flat uColor ---
const char* kTexVertexShader =
    "layout(location = 0) in vec3 aPos;\n"
    "layout(location = 1) in vec3 aNormal;\n"
    "layout(location = 3) in vec2 aTexCoord;\n"
    "uniform mat4 uModel;\n"
    "uniform mat4 uView;\n"
    "uniform mat4 uProj;\n"
    "out vec3 vWorldPos;\n"
    "out vec3 vNormal;\n"
    "out vec2 vUV;\n"
    "void main()\n"
    "{\n"
    "    vec4 worldPos = uModel * vec4(aPos, 1.0);\n"
    "    vWorldPos = worldPos.xyz;\n"
    "    vNormal = mat3(transpose(inverse(uModel))) * aNormal;\n"
    "    vUV = aTexCoord;\n"
    "    gl_Position = uProj * uView * worldPos;\n"
    "}\n";

const char* kTexFragmentShader =
    "in vec3 vWorldPos;\n"
    "in vec3 vNormal;\n"
    "in vec2 vUV;\n"
    "uniform sampler2D uColorTex;\n"
    "uniform int uLightCount;\n"
    "uniform vec3 uLightPos;\n"
    "uniform vec3 uLightColor;\n"
    "out vec4 FragColor;\n"
    "void main()\n"
    "{\n"
    "    vec3 texColor = texture(uColorTex, vUV).rgb;\n"
    "    vec3 n = normalize(vNormal);\n"
    "    vec3 ambient = texColor * 0.15;\n"
    "    vec3 diffuse = vec3(0.0);\n"
    "    if (uLightCount > 0)\n"
    "    {\n"
    "        vec3 l = normalize(uLightPos - vWorldPos);\n"
    "        float ndl = max(dot(n, l), 0.0);\n"
    "        diffuse = texColor * uLightColor * ndl;\n"
    "    }\n"
    "    FragColor = vec4(ambient + diffuse, 1.0);\n"
    "}\n";

float HillsHeight(float x, float z)
{
    return sinf(x * 0.4f) * cosf(z * 0.4f) * 0.6f;
}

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

// Template for the lit (basic_vs/basic_fs) shader family.
Material* createBaseMaterial(const std::string& name)
{
    Material* mat = MaterialManager::getSingleton().create(name);
    Pass* pass = mat->createTechnique()->createPass();
    pass->setVertexProgram("basic_vs");
    pass->setFragmentProgram("basic_fs");
    pass->setDepthWrite(true);
    pass->setDepthCheck(true);
    pass->setCullingMode(CULL_NONE);

    pass->getVertexProgramParameters()->setNamedAutoConstant("uModel", ACT_WORLD_MATRIX);
    pass->getVertexProgramParameters()->setNamedAutoConstant("uView", ACT_VIEW_MATRIX);
    pass->getVertexProgramParameters()->setNamedAutoConstant("uProj", ACT_PROJECTION_MATRIX);
    pass->getFragmentProgramParameters()->setNamedAutoConstant("uLightCount", ACT_LIGHT_COUNT);
    pass->getFragmentProgramParameters()->setNamedAutoConstant("uLightPos", ACT_LIGHT_POSITION, 0);
    pass->getFragmentProgramParameters()->setNamedAutoConstant("uLightColor", ACT_LIGHT_DIFFUSE_COLOUR, 0);
    return mat;
}

// Template for the flat (unlit) shader family - different shaders, no light
// uniforms, but the same pattern: create one base, clone for each colour.
Material* createFlatBaseMaterial(const std::string& name)
{
    Material* mat = MaterialManager::getSingleton().create(name);
    Pass* pass = mat->createTechnique()->createPass();
    pass->setVertexProgram("flat_vs");
    pass->setFragmentProgram("flat_fs");
    pass->setDepthWrite(true);
    pass->setDepthCheck(true);
    pass->setCullingMode(CULL_NONE);

    pass->getVertexProgramParameters()->setNamedAutoConstant("uModel", ACT_WORLD_MATRIX);
    pass->getVertexProgramParameters()->setNamedAutoConstant("uView", ACT_VIEW_MATRIX);
    pass->getVertexProgramParameters()->setNamedAutoConstant("uProj", ACT_PROJECTION_MATRIX);
    return mat;
}

// Lit + textured material (kTexVertexShader/kTexFragmentShader) - same
// lighting model as createBaseMaterial(), modulated by a sampled texture
// instead of a flat uColor.
Material* createTexturedMaterial(const std::string& name, Texture* texture)
{
    Material* mat = MaterialManager::getSingleton().create(name);
    Pass* pass = mat->createTechnique()->createPass();
    pass->setVertexProgram("tex_vs");
    pass->setFragmentProgram("tex_fs");
    pass->setDepthWrite(true);
    pass->setDepthCheck(true);
    pass->setCullingMode(CULL_NONE);
    pass->addTextureUnit(0, texture, "uColorTex");

    pass->getVertexProgramParameters()->setNamedAutoConstant("uModel", ACT_WORLD_MATRIX);
    pass->getVertexProgramParameters()->setNamedAutoConstant("uView", ACT_VIEW_MATRIX);
    pass->getVertexProgramParameters()->setNamedAutoConstant("uProj", ACT_PROJECTION_MATRIX);
    pass->getFragmentProgramParameters()->setNamedAutoConstant("uLightCount", ACT_LIGHT_COUNT);
    pass->getFragmentProgramParameters()->setNamedAutoConstant("uLightPos", ACT_LIGHT_POSITION, 0);
    pass->getFragmentProgramParameters()->setNamedAutoConstant("uLightColor", ACT_LIGHT_DIFFUSE_COLOUR, 0);
    return mat;
}

// Clone a base material and set its diffuse colour - avoids repeating all the
// shader / auto-constant boilerplate per colour variant.
Material* cloneColored(const char* baseName, const char* newName, float r, float g, float b)
{
    Material* mat = MaterialManager::getSingleton().clone(baseName, newName);
    mat->getBestPass()->getFragmentProgramParameters()->setNamedConstant("uColor", r, g, b);
    return mat;
}

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("SceneDemoBasics", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }

    // Shared assets (models/textures/...) live once at <repo root>/assets,
    // not copied per-demo - the demo runs from <repo root>/bin, so this
    // search path (not a build-time copy step) is how "models/foo.mesh"
    // below resolves to "../assets/models/foo.mesh" on disk.
    FileSystem::getSingleton().addSearchPath("../assets");

    RenderSystem rs;
    if (!rs.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;
    rs.setClearColor(0.05f, 0.06f, 0.09f, 1.0f);

    GpuProgramManager::getSingleton().createProgram("basic_vs", kVertexShader, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("basic_fs", kFragmentShader, GpuProgram::FRAGMENT_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("flat_vs", kFlatVertexShader, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("flat_fs", kFlatFragmentShader, GpuProgram::FRAGMENT_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("tex_vs", kTexVertexShader, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("tex_fs", kTexFragmentShader, GpuProgram::FRAGMENT_PROGRAM);

    Material* baseMat = createBaseMaterial("BaseMat");
    Material* flatBaseMat = createFlatBaseMaterial("FlatBaseMat");
    Material* groundMat      = cloneColored("BaseMat", "GroundMat",      0.35f, 0.40f, 0.35f);
    Material* boxMat         = cloneColored("BaseMat", "BoxMat",         0.80f, 0.25f, 0.20f);
    Material* sphereMat      = cloneColored("BaseMat", "SphereMat",      0.20f, 0.40f, 0.85f);
    Material* cylinderMat    = cloneColored("BaseMat", "CylinderMat",    0.80f, 0.70f, 0.20f);
    Material* coneMat        = cloneColored("BaseMat", "ConeMat",        0.70f, 0.30f, 0.70f);
    Material* capsuleMat     = cloneColored("BaseMat", "CapsuleMat",     0.20f, 0.75f, 0.70f);
    Material* torusMat       = cloneColored("BaseMat", "TorusMat",       0.85f, 0.50f, 0.15f);
    Material* hillsMat       = cloneColored("BaseMat", "HillsMat",       0.30f, 0.55f, 0.30f);
    Material* heightfieldMat = cloneColored("BaseMat", "HeightfieldMat", 0.55f, 0.45f, 0.35f);

    MeshManager& meshMgr = MeshManager::getSingleton();
    Mesh* groundMesh = meshMgr.createPlane("ground", 40.0f, 40.0f, 4.0f);
    Mesh* boxMesh = meshMgr.createBox("box", 1.0f, 1.0f, 1.0f);
    Mesh* sphereMesh = meshMgr.createSphere("sphere", 0.6f);
    Mesh* cylinderMesh = meshMgr.createCylinder("cylinder", 0.5f, 1.2f);
    Mesh* coneMesh = meshMgr.createCone("cone", 0.6f, 1.2f);
    Mesh* capsuleMesh = meshMgr.createCapsule("capsule", 0.4f, 0.8f);
    Mesh* torusMesh = meshMgr.createTorus("torus", 0.6f, 0.2f);
    Mesh* hillsMesh = meshMgr.createHillsPlane("hills", 8.0f, 8.0f, 16, 16, HillsHeight);

    std::vector<float> heights(8 * 8);
    for (size_t i = 0; i < heights.size(); ++i) heights[i] = sinf((float)i * 0.3f) * 0.4f;
    Mesh* heightfieldMesh = meshMgr.createHeightfield("heightfield", heights.data(), 8, 8, 1.0f);


    Mesh* ogreHeadMesh = meshMgr.load("ogrehead", "models/ogrehead.mesh");
    Texture* ogreSkinTex = TextureManager::getSingleton().createManual("GreenSkin");
    if (!ogreSkinTex->loadFromFile("textures/GreenSkin.jpg"))
        Log::error("SceneDemoBasics: failed to load textures/GreenSkin.jpg");

    if (ogreHeadMesh)
    {
        BoundingBox b = ogreHeadMesh->getBoundingBox();
        Log::info("SceneDemoBasics: ogrehead.mesh loaded, %zu submesh(es), bounds min(%.2f,%.2f,%.2f) max(%.2f,%.2f,%.2f)",
            ogreHeadMesh->getSubMeshes().size(), b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z);
    }
    else
    {
        Log::error("SceneDemoBasics: failed to load models/ogrehead.mesh");
    }

    BatchRenderer debugBatch;
    if (!debugBatch.Init())
        Log::error("BatchRenderer::Init failed - debug grid/bounds won't draw");

    Aurora::Scene::Scene scene;

    GameObject* ground = scene.create("Ground");
    MeshRenderer* groundMR = ground->addComponent<MeshRenderer>();
    groundMR->setMesh(groundMesh);
    groundMR->setMaterial(groundMat);
    ground->setFlag(GOF_DEBUG_DRAW_BOUNDS, true);

    makeInstance(scene, "Box", boxMesh, boxMat, Vec3(-9.0f, 0.5f, 0.0f));
    makeInstance(scene, "Sphere", sphereMesh, sphereMat, Vec3(-6.5f, 0.6f, 0.0f));
    makeInstance(scene, "Cylinder", cylinderMesh, cylinderMat, Vec3(-4.0f, 0.0f, 0.0f));
    makeInstance(scene, "Cone", coneMesh, coneMat, Vec3(-1.5f, 0.0f, 0.0f));
    makeInstance(scene, "Capsule", capsuleMesh, capsuleMat, Vec3(1.0f, 0.0f, 0.0f));
    // A flat-shaded box using a completely different shader family.
    Material* flatBoxMat = cloneColored("FlatBaseMat", "FlatBoxMat", 1.0f, 0.5f, 0.0f);
    makeInstance(scene, "FlatBox", boxMesh, flatBoxMat, Vec3(5.5f, 0.5f, 2.0f));

    makeInstance(scene, "Torus", torusMesh, torusMat, Vec3(3.5f, 0.8f, 0.0f));
    makeInstance(scene, "Hills", hillsMesh, hillsMat, Vec3(0.0f, 0.0f, -8.0f));
    makeInstance(scene, "Heightfield", heightfieldMesh, heightfieldMat, Vec3(-3.5f, 0.0f, 6.0f));

    if (ogreHeadMesh)
    {
        // Real Ogre-scale asset: ~58 units across, versus ~1-2 for our
        // procedural primitives - scale down to a comparable prop size.
        GameObject* ogreHead = scene.create("OgreHead");
        ogreHead->setPosition(Vec3(12.0f, 1.5f, -4.0f));
        ogreHead->setScale(Vec3(0.05f, 0.05f, 0.05f));
        ogreHead->setFlag(GOF_DEBUG_DRAW_BOUNDS, true);

        MeshRenderer* mr = ogreHead->addComponent<MeshRenderer>();
        mr->setMesh(ogreHeadMesh);

        // Per-submesh materials, matching Ogre's own Ogre.material names -
        // submesh order comes straight from the .mesh file (see the
        // "OgreMeshReader: submesh '...'" log lines at load time above):
        // 0=Eyes, 1=Skin, 2=Earring, 3=Tusks.
        Material* eyesMat = cloneColored("BaseMat", "OgreEyesMat", 0.9f, 0.9f, 0.85f);
        Material* skinMat = createTexturedMaterial("OgreSkinMat", ogreSkinTex);
        Material* earringMat = cloneColored("BaseMat", "OgreEarringMat", 0.8f, 0.7f, 0.1f);
        Material* tusksMat = cloneColored("BaseMat", "OgreTusksMat", 0.9f, 0.85f, 0.75f);
        mr->setMaterial(0, eyesMat);
        mr->setMaterial(1, skinMat);
        mr->setMaterial(2, earringMat);
        mr->setMaterial(3, tusksMat);
    }

    // Scatter a grid of small boxes over a wide area so the octree actually
    // has enough spread to subdivide into more than one or two nodes.
    Material* scatterMat = cloneColored("BaseMat", "ScatterMat", 0.5f, 0.5f, 0.6f);
    const int scatterGrid = 14;
    const float scatterSpacing = 6.0f;
    for (int gz = 0; gz < scatterGrid; ++gz)
    {
        for (int gx = 0; gx < scatterGrid; ++gx)
        {
            float x = (gx - scatterGrid * 0.5f) * scatterSpacing;
            float z = (gz - scatterGrid * 0.5f) * scatterSpacing + 40.0f;
            float y = 0.3f + 0.2f * sinf((float)gx * 1.7f + (float)gz * 0.9f);
            char name[32];
            snprintf(name, sizeof(name), "Scatter_%d_%d", gx, gz);
            makeInstance(scene, name, boxMesh, scatterMat, Vec3(x, y, z));
        }
    }

    GameObject* lightGo = scene.create("Light");
    lightGo->setPosition(Vec3(6.0f, 9.0f, 6.0f));
    LightComponent* lightComp = lightGo->addComponent<LightComponent>();
    lightComp->getLight().setDiffuseColour(1.0f, 0.97f, 0.9f);

    GameObject* camGo = scene.create("Camera");
    camGo->setPosition(Vec3(-3.0f, 6.0f, 16.0f));
    CameraComponent* cam = camGo->addComponent<CameraComponent>();
    camGo->addComponent<FreeFlyComponent>();
    scene.setActiveCamera(cam);

    scene.setDebugBatch(&debugBatch);
    scene.setShowGrid(true);
    scene.setGridSize(20, 1.0f);

    scene.setUseOctree(true);
    scene.rebuildOctree();
    scene.setShowOctree(true);

    Log::info("SceneDemoBasics: WASD to move, hold right mouse button to look");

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

        scene.update(dt);

        rs.setViewport(0, 0, width, height);
        rs.clear();
        rs.resetFrameStats();

        int total = 0;
        int drawn = scene.render(rs, aspect, &total);

        debugBatch.SetDefault3DState();
        scene.renderDebug(aspect);
        debugBatch.DrawRenderBatch();

        RenderSystem::FrameStats stats = rs.getFrameStats();

        Mat4 ortho2D = Mat4::Ortho(0.0f, (float)width, (float)height, 0.0f, -1.0f, 1.0f);
        debugBatch.SetProjection(ortho2D);
        debugBatch.SetDepthTest(false);
        debugBatch.SetDepthWrite(false);
        debugBatch.SetBlend(true);
        debugBatch.SetCullFace(false);
        
        char hud[256];
        float fps = (dt > 0.0f) ? 1.0f / dt : 0.0f;
        snprintf(hud, sizeof(hud), "FPS: %.1f   objects: %d/%d   drawcalls: %zu   program: %zu   texture: %zu",
        fps, drawn, total, stats.drawCalls, stats.programSwitches, stats.textureSwitches);
        debugBatch.SetColor(40,40,40, (unsigned char)255);
        debugBatch.DrawRect(8.0f, 8.0f, width - 16.0f, 20.0f, true);
        debugBatch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
        debugBatch.DrawText(10.0f, 10.0f, 16.0f, hud);
        debugBatch.DrawRenderBatch();

     

        window.swapBuffers();
    }

    debugBatch.Shutdown();
    MaterialManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    TextureManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    rs.shutdown();
    window.destroy();
    return 0;
}
