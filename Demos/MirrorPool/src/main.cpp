/** ****************************************************************************
  MirrorPoolDemo - tests RenderTexture, Texture as sampler, projective
  texturing (ACT_TEXTURE_VIEWPROJ_MATRIX) and RenderTarget switching.

  A calm water plane reflects the colourful towers around it. The reflection is
  rendered to a 512x512 RenderTexture from a mirrored camera, then sampled with
  projective coordinates onto the water surface.
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/RenderTexture.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Texture.h"
#include "Aurora/FileSystem.h"
#include "Camera.h"
#include "CameraMan.h"
#include "SDLPlatformWindow.h"

#include <chrono>
#include <cstdint>

using namespace Aurora;
using Clock = std::chrono::steady_clock;

namespace
{

#pragma pack(push, 1)
struct VertexPN
{
    float x, y, z;
    float nx, ny, nz;
};

struct VertexPNT
{
    float x, y, z;
    float nx, ny, nz;
    float u, v;
};
#pragma pack(pop)

SubMesh* makeBox(Mesh* mesh, const Vec3& minCorner, const Vec3& maxCorner)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 24;
    sm->indexData->indexCount = 36;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, offsetof(VertexPN, x),  VET_FLOAT3, VES_POSITION);
    decl->addElement(0, offsetof(VertexPN, nx), VET_FLOAT3, VES_NORMAL);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 24, HBU_STATIC);
    vb->lock();
    VertexPN* v = static_cast<VertexPN*>(vb->getDataPtr());

    float x0 = minCorner.x, x1 = maxCorner.x;
    float y0 = minCorner.y, y1 = maxCorner.y;
    float z0 = minCorner.z, z1 = maxCorner.z;

    v[0]  = { x1, y0, z0,  1, 0, 0 };
    v[1]  = { x1, y1, z0,  1, 0, 0 };
    v[2]  = { x1, y1, z1,  1, 0, 0 };
    v[3]  = { x1, y0, z1,  1, 0, 0 };
    v[4]  = { x0, y0, z1, -1, 0, 0 };
    v[5]  = { x0, y1, z1, -1, 0, 0 };
    v[6]  = { x0, y1, z0, -1, 0, 0 };
    v[7]  = { x0, y0, z0, -1, 0, 0 };
    v[8]  = { x0, y1, z0,  0, 1, 0 };
    v[9]  = { x0, y1, z1,  0, 1, 0 };
    v[10] = { x1, y1, z1,  0, 1, 0 };
    v[11] = { x1, y1, z0,  0, 1, 0 };
    v[12] = { x0, y0, z1,  0,-1, 0 };
    v[13] = { x0, y0, z0,  0,-1, 0 };
    v[14] = { x1, y0, z0,  0,-1, 0 };
    v[15] = { x1, y0, z1,  0,-1, 0 };
    v[16] = { x1, y0, z0,  0, 0, 1 };
    v[17] = { x1, y1, z0,  0, 0, 1 };
    v[18] = { x0, y1, z0,  0, 0, 1 };
    v[19] = { x0, y0, z0,  0, 0, 1 };
    v[20] = { x0, y0, z1,  0, 0,-1 };
    v[21] = { x0, y1, z1,  0, 0,-1 };
    v[22] = { x1, y1, z1,  0, 0,-1 };
    v[23] = { x1, y0, z1,  0, 0,-1 };
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT, 36, HBU_STATIC);
    ib->lock();
    uint16_t* idx = static_cast<uint16_t*>(ib->getDataPtr());
    for (int face = 0; face < 6; ++face)
    {
        int base = face * 4;
        idx[face * 6 + 0] = base + 0;
        idx[face * 6 + 1] = base + 2;
        idx[face * 6 + 2] = base + 1;
        idx[face * 6 + 3] = base + 0;
        idx[face * 6 + 4] = base + 3;
        idx[face * 6 + 5] = base + 2;
    }
    ib->unlock();
    sm->indexData->indexBuffer = ib;

    return sm;
}

SubMesh* makePlane(Mesh* mesh, float size)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 4;
    sm->indexData->indexCount = 6;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, offsetof(VertexPNT, x),  VET_FLOAT3, VES_POSITION);
    decl->addElement(0, offsetof(VertexPNT, nx), VET_FLOAT3, VES_NORMAL);
    decl->addElement(0, offsetof(VertexPNT, u), VET_FLOAT2, VES_TEXTURE_COORDINATES, 0);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 4, HBU_STATIC);
    vb->lock();
    VertexPNT* v = static_cast<VertexPNT*>(vb->getDataPtr());
    float s = size * 0.5f;
    v[0] = { -s, 0, -s, 0, 1, 0, 0, 0 };
    v[1] = {  s, 0, -s, 0, 1, 0, 1, 0 };
    v[2] = {  s, 0,  s, 0, 1, 0, 1, 1 };
    v[3] = { -s, 0,  s, 0, 1, 0, 0, 1 };
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT, 6, HBU_STATIC);
    ib->lock();
    uint16_t* idx = static_cast<uint16_t*>(ib->getDataPtr());
    idx[0] = 0; idx[1] = 2; idx[2] = 1;
    idx[3] = 0; idx[4] = 3; idx[5] = 2;
    ib->unlock();
    sm->indexData->indexBuffer = ib;

    return sm;
}

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("MirrorPoolDemo - Aurora RenderTexture", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }
    FileSystem::getSingleton().addSearchPath("shaders");
    FileSystem::getSingleton().addSearchPath("Demos/MirrorPool/shaders");
    FileSystem::getSingleton().addSearchPath("../Demos/MirrorPool/shaders");

    RenderSystem renderSystem;
    if (!renderSystem.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;
    renderSystem.setClearColor(0.04f, 0.04f, 0.08f, 1.0f);

    GpuProgramManager::getSingleton().createProgram("reflect_vs",
        FileSystem::getSingleton().readText("reflect.vert"), GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("reflect_fs",
        FileSystem::getSingleton().readText("reflect.frag"), GpuProgram::FRAGMENT_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("water_vs",
        FileSystem::getSingleton().readText("mirrorpool.vert"), GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("water_fs",
        FileSystem::getSingleton().readText("mirrorpool.frag"), GpuProgram::FRAGMENT_PROGRAM);

    Material* solidMat = MaterialManager::getSingleton().create("SolidReflectable");
    Pass* solidPass = solidMat->createTechnique()->createPass();
    solidPass->setVertexProgram("reflect_vs");
    solidPass->setFragmentProgram("reflect_fs");
    solidPass->setDepthWrite(true);
    solidPass->setDepthCheck(true);
    solidPass->setCullingMode(CULL_CLOCKWISE);
    solidPass->getFragmentProgramParameters()->setNamedConstant("uLightDir", 0.3f, -1.0f, 0.4f);

    RenderTexture* reflectionRTT = RenderTextureManager::getSingleton().createManual(
        "ReflectionRTT", 512, 512, PF_R8G8B8A8, true);
    if (!reflectionRTT)
    {
        Log::error("Failed to create reflection render texture");
        return 1;
    }

    Material* waterMat = MaterialManager::getSingleton().create("Water");
    Pass* waterPass = waterMat->createTechnique()->createPass();
    waterPass->setVertexProgram("water_vs");
    waterPass->setFragmentProgram("water_fs");
    waterPass->setDepthWrite(false);
    waterPass->setDepthCheck(true);
    waterPass->setCullingMode(CULL_NONE);
    waterPass->setSceneBlending(SBF_SOURCE_ALPHA, SBF_ONE_MINUS_SOURCE_ALPHA);
    waterPass->addTextureUnit(0, reflectionRTT->getColourTexture(), "uReflectionTex");
    waterPass->getFragmentProgramParameters()->setNamedConstant("uLightDir", 0.3f, -1.0f, 0.4f);
    waterPass->getVertexProgramParameters()->setNamedAutoConstant("uTextureViewProj", ACT_TEXTURE_VIEWPROJ_MATRIX);

    Mesh* sceneMesh = MeshManager::getSingleton().createManual("scene");
    SubMesh* towers[4];
    Vec3 towerColors[4] = {
        Vec3(0.85f, 0.25f, 0.25f),
        Vec3(0.25f, 0.75f, 0.35f),
        Vec3(0.25f, 0.45f, 0.85f),
        Vec3(0.85f, 0.75f, 0.25f),
    };
    for (int i = 0; i < 4; ++i)
    {
        float ang = i * 90.0f * 3.14159f / 180.0f;
        float x = cosf(ang) * 4.0f;
        float z = sinf(ang) * 4.0f;
        towers[i] = makeBox(sceneMesh, Vec3(x - 0.6f, 0.0f, z - 0.6f),
                                    Vec3(x + 0.6f, 3.0f + (i % 2) * 1.5f, z + 0.6f));
        // Use per-instance data through material parameters is not supported;
        // we will set uColor per draw below.
        (void)towerColors;
    }

    Mesh* waterMesh = MeshManager::getSingleton().createManual("water");
    SubMesh* waterPlane = makePlane(waterMesh, 18.0f);

    Camera camera;
    camera.setPosition(Vec3(0.0f, 3.5f, 9.0f));
    camera.lookAt(Vec3(0.0f, 0.0f, 0.0f));
    camera.setFOV(60.0f);
    camera.setNearClip(0.1f);
    camera.setFarClip(100.0f);
    CameraMan cameraMan(&camera);
    cameraMan.setMoveSpeed(4.0f);

    Camera reflectedCamera;

    Clock::time_point last = Clock::now();
    float time = 0.0f;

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

        // ----- Reflected camera (mirror across Y=0) -----
        Vec3 camPos = camera.getPosition();
        reflectedCamera.setPosition(Vec3(camPos.x, -camPos.y, camPos.z));
        reflectedCamera.setYawPitch(camera.getYaw(), -camera.getPitch());
        reflectedCamera.setFOV(camera.getFOV());
        reflectedCamera.setNearClip(camera.getNearClip());
        reflectedCamera.setFarClip(camera.getFarClip());

        Mat4 reflectProj = reflectedCamera.getProjectionMatrix(1.0f); // RTT is square
        Mat4 reflectView = reflectedCamera.getViewMatrix();
        Mat4 textureViewProj = reflectProj * reflectView;
        renderSystem.setTextureViewProj(textureViewProj);

        // ----- Render reflection to RTT -----
        renderSystem.setRenderTarget(reflectionRTT);
        renderSystem.setViewport(0, 0, reflectionRTT->getWidth(), reflectionRTT->getHeight());
        renderSystem.setClearColor(0.04f, 0.04f, 0.08f, 1.0f);
        renderSystem.clear();
        renderSystem.setProjection(reflectProj);
        renderSystem.setView(reflectView);

        for (int i = 0; i < 4; ++i)
        {
            solidPass->getFragmentProgramParameters()->setNamedConstant("uColor",
                towerColors[i].x, towerColors[i].y, towerColors[i].z);
            renderSystem.setModel(Mat4());
            renderSystem.renderSubMesh(towers[i], solidMat);
        }

        // ----- Render main scene -----
        renderSystem.setRenderTarget(nullptr);
        renderSystem.setViewport(0, 0, width, height);
        renderSystem.setClearColor(0.04f, 0.04f, 0.08f, 1.0f);
        renderSystem.clear();
        renderSystem.setProjection(camera.getProjectionMatrix(width / static_cast<float>(height)));
        renderSystem.setView(camera.getViewMatrix());

        for (int i = 0; i < 4; ++i)
        {
            solidPass->getFragmentProgramParameters()->setNamedConstant("uColor",
                towerColors[i].x, towerColors[i].y, towerColors[i].z);
            renderSystem.setModel(Mat4());
            renderSystem.renderSubMesh(towers[i], solidMat);
        }

        waterPass->getFragmentProgramParameters()->setNamedConstant("uTime", time);
        renderSystem.setModel(Mat4());
        renderSystem.renderSubMesh(waterPlane, waterMat);

        window.swapBuffers();
    }

    MaterialManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    RenderTextureManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    renderSystem.shutdown();
    window.destroy();
    return 0;
}
