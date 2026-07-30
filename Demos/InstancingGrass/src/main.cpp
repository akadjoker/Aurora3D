/** ****************************************************************************
  InstancingGrassDemo - stresses RenderSystem::renderSubMeshInstanced().

  Same 3-blade-cross grass mesh and texture as the Grass demo, but the whole
  field (thousands of blades) is drawn with a SINGLE hardware-instanced draw
  call instead of one draw call per blade - see GrassApp::run() for the
  per-instance-draw-call version this is meant to be compared against.
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Texture.h"
#include "Aurora/Batch.h"
#include "Aurora/FileSystem.h"
#include "Camera.h"
#include "CameraMan.h"
#include "SDLPlatformWindow.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>

using namespace Aurora;
using Clock = std::chrono::steady_clock;

namespace
{

#pragma pack(push, 1)
struct GrassVertex
{
    float x, y, z;
    float nx, ny, nz;
    float u, v;
};
#pragma pack(pop)

const float GRASS_WIDTH = 40.0f;
const float GRASS_HEIGHT = 40.0f;

// Same 3-intersecting-planes blade cross as Demos/Grass, corrected to the
// two distinct triangles per plane (0,3,1) and (0,2,3) - the original Grass
// demo duplicated the first triangle instead of using the second one, so
// every blade there is only ever half-drawn.
SubMesh* createGrassMesh(Mesh* mesh)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexStart = 0;
    sm->vertexData->vertexCount = 12;
    sm->indexData->indexCount = 18;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, 0, VET_FLOAT3, VES_POSITION);
    decl->addElement(0, sizeof(float) * 3, VET_FLOAT3, VES_NORMAL);
    decl->addElement(0, sizeof(float) * 6, VET_FLOAT2, VES_TEXTURE_COORDINATES, 0);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), sm->vertexData->vertexCount, HBU_STATIC);
    vb->lock();
    GrassVertex* verts = static_cast<GrassVertex*>(vb->getDataPtr());

    for (unsigned int i = 0; i < 3; i++)
    {
        float x = std::cos(degToRad(i * 60.0f)) * GRASS_WIDTH / 2.0f;
        float z = std::sin(degToRad(i * 60.0f)) * GRASS_WIDTH / 2.0f;

        for (unsigned int j = 0; j < 4; j++)
        {
            GrassVertex& vert = verts[i * 4 + j];
            vert.x = (j < 2) ? -x : x;
            vert.y = (j % 2 == 0) ? GRASS_HEIGHT : 0.0f;
            vert.z = (j < 2) ? -z : z;
            vert.nx = 0.0f;
            vert.ny = 1.0f;
            vert.nz = 0.0f;
            vert.u = (j < 2) ? 0.0f : 1.0f;
            vert.v = (j % 2);
        }
    }
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT, sm->indexData->indexCount, HBU_STATIC);
    ib->lock();
    uint16_t* indices = static_cast<uint16_t*>(ib->getDataPtr());
    for (unsigned int i = 0; i < 3; i++)
    {
        unsigned int off = i * 4;
        *indices++ = 0 + off; *indices++ = 3 + off; *indices++ = 1 + off;
        *indices++ = 0 + off; *indices++ = 2 + off; *indices++ = 3 + off;
    }
    ib->unlock();
    sm->indexData->indexBuffer = ib;

    return sm;
}

SubMesh* createGroundMesh(Mesh* mesh, float halfSize)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 4;
    sm->indexData->indexCount = 6;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, 0, VET_FLOAT3, VES_POSITION);
    decl->addElement(0, sizeof(float) * 3, VET_FLOAT3, VES_NORMAL);
    decl->addElement(0, sizeof(float) * 6, VET_FLOAT2, VES_TEXTURE_COORDINATES, 0);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 4, HBU_STATIC);
    vb->lock();
    GrassVertex* verts = static_cast<GrassVertex*>(vb->getDataPtr());
    verts[0] = {-halfSize, 0, -halfSize, 0, 1, 0, 0, 0};
    verts[1] = { halfSize, 0, -halfSize, 0, 1, 0, 1, 0};
    verts[2] = { halfSize, 0,  halfSize, 0, 1, 0, 1, 1};
    verts[3] = {-halfSize, 0,  halfSize, 0, 1, 0, 0, 1};
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT, 6, HBU_STATIC);
    ib->lock();
    uint16_t* indices = static_cast<uint16_t*>(ib->getDataPtr());
    indices[0] = 0; indices[1] = 2; indices[2] = 1;
    indices[3] = 0; indices[4] = 3; indices[5] = 2;
    ib->unlock();
    sm->indexData->indexBuffer = ib;

    return sm;
}

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("InstancingGrassDemo - HW instanced draw", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }

    RenderSystem renderSystem;
    if (!renderSystem.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;
    renderSystem.setClearColor(0.45f, 0.55f, 0.75f, 1.0f);

    FileSystem::getSingleton().addSearchPath("shaders");
    FileSystem::getSingleton().addSearchPath("textures");

    std::string grassVs = FileSystem::getSingleton().readText("grass_instanced.vert");
    std::string grassFs = FileSystem::getSingleton().readText("grass_instanced.frag");
    std::string groundVs = FileSystem::getSingleton().readText("ground_flat.vert");
    std::string groundFs = FileSystem::getSingleton().readText("ground_flat.frag");
    if (grassVs.empty() || grassFs.empty() || groundVs.empty() || groundFs.empty())
    {
        Log::error("Failed to load shaders");
        return 1;
    }

    GpuProgramManager::getSingleton().createProgram("grass_inst_vs", grassVs, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("grass_inst_fs", grassFs, GpuProgram::FRAGMENT_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("ground_flat_vs", groundVs, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("ground_flat_fs", groundFs, GpuProgram::FRAGMENT_PROGRAM);

    Texture* grassTex = TextureManager::getSingleton().createManual("grass_blade");
    grassTex->setFilter(TFO_TRILINEAR);
    grassTex->setAddressMode(TAM_CLAMP);
    grassTex->loadFromFile("gras_02.png");

    Material* grassMat = MaterialManager::getSingleton().create("GrassInstanced");
    Pass* grassPass = grassMat->createTechnique()->createPass();
    grassPass->setVertexProgram("grass_inst_vs");
    grassPass->setFragmentProgram("grass_inst_fs");
    grassPass->addTextureUnit(0, grassTex, "uDiffuseMap");
    grassPass->setDepthWrite(true);
    grassPass->setDepthCheck(true);
    grassPass->setCullingMode(CULL_NONE);

    Material* groundMat = MaterialManager::getSingleton().create("GroundFlat");
    Pass* groundPass = groundMat->createTechnique()->createPass();
    groundPass->setVertexProgram("ground_flat_vs");
    groundPass->setFragmentProgram("ground_flat_fs");
    groundPass->setDepthWrite(true);
    groundPass->setDepthCheck(true);
    groundPass->setCullingMode(CULL_CLOCKWISE);
    groundPass->getFragmentProgramParameters()->setNamedConstant("uColour", 0.25f, 0.35f, 0.15f);

    Mesh* mesh = MeshManager::getSingleton().createManual("instancingScene");
    SubMesh* grassSM = createGrassMesh(mesh);

    // Density: spacing/range control the stress level - this is ~16x the
    // Grass demo's ~784 blades, drawn in one instanced call instead of one
    // draw call per blade.
    const float spacing = 8.0f;
    const float range = 450.0f;
    SubMesh* groundSM = createGroundMesh(mesh, range + 80.0f);

    std::vector<Mat4> instanceTransforms;
    for (float x = -range; x < range; x += spacing)
    {
        for (float z = -range; z < range; z += spacing)
        {
            float rx = (std::rand() / static_cast<float>(RAND_MAX)) * (spacing * 0.7f) - spacing * 0.35f;
            float rz = (std::rand() / static_cast<float>(RAND_MAX)) * (spacing * 0.7f) - spacing * 0.35f;
            float scaleY = 0.8f + (std::rand() / static_cast<float>(RAND_MAX)) * 0.4f;

            Mat4 model = Mat4();
            model = Mat4::Translate(x + rx, 0.0f, z + rz) * model;
            model = Mat4::Scale(1.0f, scaleY, 1.0f) * model;
            instanceTransforms.push_back(model);
        }
    }
    size_t instanceCount = instanceTransforms.size();

    // Per-instance matrix stream: 16 floats (one Mat4::x[16], column-major)
    // per instance, uploaded once since instance placement never changes.
    HardwareVertexBuffer* instanceBuffer = new HardwareVertexBuffer(sizeof(float) * 16, instanceCount, HBU_STATIC);
    instanceBuffer->lock();
    float* instanceData = static_cast<float*>(instanceBuffer->getDataPtr());
    for (size_t i = 0; i < instanceCount; ++i)
        std::memcpy(instanceData + i * 16, instanceTransforms[i].x, sizeof(float) * 16);
    instanceBuffer->unlock();

    Log::info("InstancingGrassDemo: %zu blade instances in 1 draw call (spacing=%.1f range=%.1f)",
        instanceCount, spacing, range);

    Camera camera;
    camera.setPosition(Vec3(0.0f, 110.0f, 240.0f));
    camera.lookAt(Vec3(0.0f, 10.0f, 0.0f));
    camera.setFOV(50.0f);
    camera.setNearClip(0.1f);
    camera.setFarClip(3000.0f);
    CameraMan cameraMan(&camera);
    cameraMan.setMoveSpeed(80.0f);

    BatchRenderer batch;
    if (!batch.Init())
    {
        Log::error("BatchRenderer::Init failed");
        return 1;
    }
    batch.Resize(window.getWidth(), window.getHeight());

    float time = 0.0f;
    Clock::time_point last = Clock::now();

    while (window.isOpen())
    {
        Clock::time_point now = Clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        time += dt;

        window.pollEvents();
        if (window.isMinimized()) continue;

        cameraMan.update(dt, &window);

        int width = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;

        Vec3 lightDir(0.3f, -1.0f, 0.5f);
        Vec3 lightColour(1.0f, 1.0f, 0.85f);

        renderSystem.setViewport(0, 0, width, height);
        renderSystem.setProjection(camera.getProjectionMatrix(width / static_cast<float>(height)));
        renderSystem.setView(camera.getViewMatrix());
        renderSystem.clear();

        // ----- Draw call #1: ground (flat-shaded, non-instanced) -----
        groundPass->getFragmentProgramParameters()->setNamedConstant("uLightDir", lightDir.x, lightDir.y, lightDir.z);
        groundPass->getFragmentProgramParameters()->setNamedConstant("uLightColour", lightColour.x, lightColour.y, lightColour.z);
        renderSystem.setModel(Mat4());
        renderSystem.renderSubMesh(groundSM, groundMat);

        // ----- Draw call #2: every grass blade, instanced -----
        grassPass->getFragmentProgramParameters()->setNamedConstant("uLightDir", lightDir.x, lightDir.y, lightDir.z);
        grassPass->getFragmentProgramParameters()->setNamedConstant("uLightColour", lightColour.x, lightColour.y, lightColour.z);
        grassPass->getVertexProgramParameters()->setNamedConstant("uTime", time);
        renderSystem.renderSubMeshInstanced(grassSM, grassMat, instanceBuffer, instanceCount);

        // ----- HUD -----
        static float fpsAccum = 0.0f;
        static int fpsFrames = 0;
        static float fpsDisplay = 0.0f;
        fpsAccum += dt;
        fpsFrames++;
        if (fpsAccum >= 0.5f)
        {
            fpsDisplay = fpsFrames / fpsAccum;
            fpsAccum = 0.0f;
            fpsFrames = 0;
        }

        Mat4 ortho = Mat4::Ortho(0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, -1.0f, 1.0f);
        batch.SetProjection(ortho);
        batch.SetDepthTest(false);
        batch.SetDepthWrite(false);
        batch.SetBlend(true);
        batch.SetCullFace(false);
        batch.BeginFrame();
        batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
        char line1[96];
        snprintf(line1, sizeof(line1), "FPS: %.1f", fpsDisplay);
        batch.DrawText(10.0f, 10.0f, 16.0f, line1);
        char line2[96];
        snprintf(line2, sizeof(line2), "Blades: %zu  Draw calls: 2 (1 instanced)", instanceCount);
        batch.DrawText(10.0f, 30.0f, 16.0f, line2);
        batch.EndFrame();
        batch.DrawRenderBatch();

        window.swapBuffers();
    }

    batch.Shutdown();
    MaterialManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    TextureManager::getSingleton().removeAll();
    instanceBuffer->release();
    delete instanceBuffer;
    renderSystem.shutdown();
    window.destroy();
    return 0;
}
