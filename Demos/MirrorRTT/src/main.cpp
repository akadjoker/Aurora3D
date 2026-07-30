/** ****************************************************************************
  MirrorRTTDemo - tests RenderTexture, Viewport, RenderTarget switching and
  Texture as sampler in a "security camera" setup.

  A secondary camera looks at the scene from above and renders into a
  RenderTexture. That texture is displayed on a monitor/screen standing in the
  main scene. The main camera is free-fly.
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/RenderTexture.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Texture.h"
#include "Aurora/Light.h"
#include "Aurora/FileSystem.h"
#include "Camera.h"
#include "CameraMan.h"
#include "SDLPlatformWindow.h"

#include <chrono>
#include <cstdint>
#include <cmath>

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

SubMesh* makeScreenQuad(Mesh* mesh)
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
    v[0] = { 0.0f, 0.0f, 0.0f, 0, 0, 1, 0.0f, 0.0f };
    v[1] = { 1.0f, 0.0f, 0.0f, 0, 0, 1, 1.0f, 0.0f };
    v[2] = { 1.0f, 1.0f, 0.0f, 0, 0, 1, 1.0f, 1.0f };
    v[3] = { 0.0f, 1.0f, 0.0f, 0, 0, 1, 0.0f, 1.0f };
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

SubMesh* makeSphere(Mesh* mesh, float radius, int rings, int segments)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    int vertCount = (rings + 1) * (segments + 1);
    int idxCount = rings * segments * 6;
    sm->vertexData->vertexCount = vertCount;
    sm->indexData->indexCount = idxCount;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, offsetof(VertexPN, x),  VET_FLOAT3, VES_POSITION);
    decl->addElement(0, offsetof(VertexPN, nx), VET_FLOAT3, VES_NORMAL);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), vertCount, HBU_STATIC);
    vb->lock();
    VertexPN* v = static_cast<VertexPN*>(vb->getDataPtr());

    for (int r = 0; r <= rings; ++r)
    {
        float theta = r * Pi / rings;
        float sinTheta = sinf(theta);
        float cosTheta = cosf(theta);
        for (int s = 0; s <= segments; ++s)
        {
            float phi = s * TwoPi / segments;
            float x = sinTheta * cosf(phi);
            float y = cosTheta;
            float z = sinTheta * sinf(phi);
            Vec3 n = Vec3(x, y, z).normalized();
            *v++ = { n.x * radius, n.y * radius, n.z * radius, n.x, n.y, n.z };
        }
    }
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT, idxCount, HBU_STATIC);
    ib->lock();
    uint16_t* idx = static_cast<uint16_t*>(ib->getDataPtr());
    for (int r = 0; r < rings; ++r)
    {
        for (int s = 0; s < segments; ++s)
        {
            int cur = r * (segments + 1) + s;
            int next = cur + segments + 1;
            *idx++ = cur;
            *idx++ = next;
            *idx++ = cur + 1;
            *idx++ = cur + 1;
            *idx++ = next;
            *idx++ = next + 1;
        }
    }
    ib->unlock();
    sm->indexData->indexBuffer = ib;

    return sm;
}

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("MirrorRTTDemo - Aurora RenderTexture", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }
    FileSystem::getSingleton().addSearchPath("shaders");
    FileSystem::getSingleton().addSearchPath("Demos/MirrorRTT/shaders");
    FileSystem::getSingleton().addSearchPath("../Demos/MirrorRTT/shaders");

    RenderSystem renderSystem;
    if (!renderSystem.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;
    renderSystem.setClearColor(0.03f, 0.03f, 0.05f, 1.0f);

    GpuProgramManager::getSingleton().createProgram("scene_vs",
        FileSystem::getSingleton().readText("scene.vert"), GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("scene_fs",
        FileSystem::getSingleton().readText("scene.frag"), GpuProgram::FRAGMENT_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("screen_vs",
        FileSystem::getSingleton().readText("screen.vert"), GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("screen_fs",
        FileSystem::getSingleton().readText("screen.frag"), GpuProgram::FRAGMENT_PROGRAM);

    Material* sceneMat = MaterialManager::getSingleton().create("SceneLit");
    Pass* scenePass = sceneMat->createTechnique()->createPass();
    scenePass->setVertexProgram("scene_vs");
    scenePass->setFragmentProgram("scene_fs");
    scenePass->setDepthWrite(true);
    scenePass->setDepthCheck(true);
    scenePass->setCullingMode(CULL_CLOCKWISE);
    scenePass->getFragmentProgramParameters()->setNamedConstant("uLightColor", 1.0f, 0.95f, 0.85f);
    scenePass->getFragmentProgramParameters()->setNamedAutoConstant("uLightDir", ACT_LIGHT_DIRECTION, 0);
    scenePass->getFragmentProgramParameters()->setNamedAutoConstant("uCameraPos", ACT_CAMERA_POSITION);

    RenderTexture* rtt = RenderTextureManager::getSingleton().createManual(
        "SecurityCameraRTT", 512, 512, PF_R8G8B8A8, true);
    if (!rtt)
    {
        Log::error("Failed to create render texture");
        return 1;
    }

    Material* screenMat = MaterialManager::getSingleton().create("Screen");
    Pass* screenPass = screenMat->createTechnique()->createPass();
    screenPass->setVertexProgram("screen_vs");
    screenPass->setFragmentProgram("screen_fs");
    screenPass->setDepthWrite(true);
    screenPass->setDepthCheck(true);
    screenPass->setCullingMode(CULL_CLOCKWISE);
    screenPass->addTextureUnit(0, rtt->getColourTexture(), "uScreenTex");

    Mesh* sceneMesh = MeshManager::getSingleton().createManual("rttScene");
    SubMesh* floor = makeBox(sceneMesh, Vec3(-6.0f, -0.1f, -6.0f), Vec3(6.0f, 0.0f, 6.0f));
    SubMesh* cubeA = makeBox(sceneMesh, Vec3(-2.0f, 0.0f, -1.0f), Vec3(-0.5f, 1.5f, 0.5f));
    SubMesh* cubeB = makeBox(sceneMesh, Vec3(1.0f, 0.0f, 0.5f), Vec3(2.5f, 1.2f, 2.0f));
    SubMesh* sphere = makeSphere(sceneMesh, 0.8f, 16, 24);
    SubMesh* screen = makeScreenQuad(sceneMesh);

    Light light(LT_DIRECTIONAL);
    light.setDiffuseColour(1.0f, 0.95f, 0.85f);
    light.setDirection(Vec3(0.3f, -1.0f, 0.4f).normalized());
    renderSystem.addLight(&light);

    Camera camera;
    camera.setPosition(Vec3(4.0f, 3.0f, 7.0f));
    camera.lookAt(Vec3(0.0f, 0.5f, 0.0f));
    camera.setFOV(60.0f);
    camera.setNearClip(0.1f);
    camera.setFarClip(100.0f);
    CameraMan cameraMan(&camera);
    cameraMan.setMoveSpeed(4.0f);

    Camera securityCamera;
    securityCamera.setPosition(Vec3(0.0f, 8.0f, 0.0f));
    securityCamera.lookAt(Vec3(0.0f, 0.0f, 0.0f));
    securityCamera.setFOV(55.0f);
    securityCamera.setNearClip(0.5f);
    securityCamera.setFarClip(50.0f);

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

        // Animate security camera orbit
        float camRadius = 8.0f;
        securityCamera.setPosition(Vec3(
            cosf(time * 0.3f) * camRadius,
            7.0f + sinf(time * 0.4f) * 2.0f,
            sinf(time * 0.3f) * camRadius));
        securityCamera.lookAt(Vec3(0.0f, 0.5f, 0.0f));

        // ----- Render security camera view to RTT -----
        Mat4 rttProj = securityCamera.getProjectionMatrix(1.0f);
        Mat4 rttView = securityCamera.getViewMatrix();

        renderSystem.setRenderTarget(rtt);
        renderSystem.setViewport(0, 0, rtt->getWidth(), rtt->getHeight());
        renderSystem.setClearColor(0.03f, 0.03f, 0.05f, 1.0f);
        renderSystem.clear();
        renderSystem.setProjection(rttProj);
        renderSystem.setView(rttView);

        renderSystem.setModel(Mat4());
        renderSystem.renderSubMesh(floor, sceneMat);
        renderSystem.setModel(Mat4::Translate(-1.25f, 0.75f, -0.25f));
        renderSystem.renderSubMesh(cubeA, sceneMat);
        renderSystem.setModel(Mat4::Translate(1.75f, 0.6f, 1.25f));
        renderSystem.renderSubMesh(cubeB, sceneMat);
        renderSystem.setModel(Mat4::Translate(0.0f, 0.8f, -2.0f));
        renderSystem.renderSubMesh(sphere, sceneMat);

        // ----- Render main scene -----
        renderSystem.setRenderTarget(nullptr);
        renderSystem.setViewport(0, 0, width, height);
        renderSystem.setClearColor(0.03f, 0.03f, 0.05f, 1.0f);
        renderSystem.clear();
        renderSystem.setProjection(camera.getProjectionMatrix(width / static_cast<float>(height)));
        renderSystem.setView(camera.getViewMatrix());

        renderSystem.setModel(Mat4());
        renderSystem.renderSubMesh(floor, sceneMat);
        renderSystem.setModel(Mat4::Translate(-1.25f, 0.75f, -0.25f));
        renderSystem.renderSubMesh(cubeA, sceneMat);
        renderSystem.setModel(Mat4::Translate(1.75f, 0.6f, 1.25f));
        renderSystem.renderSubMesh(cubeB, sceneMat);
        renderSystem.setModel(Mat4::Translate(0.0f, 0.8f, -2.0f));
        renderSystem.renderSubMesh(sphere, sceneMat);

        // Security monitor standing in the scene
        Mat4 screenModel = Mat4::Translate(0.0f, 1.6f, 3.5f) *
                           Mat4::Rotate(Vec3(0.0f, 1.0f, 0.0f), 180.0f) *
                           Mat4::Scale(2.5f, 1.6f, 1.0f);
        renderSystem.setModel(screenModel);
        renderSystem.renderSubMesh(screen, screenMat);

        window.swapBuffers();
    }

    renderSystem.clearLights();
    MaterialManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    RenderTextureManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    renderSystem.shutdown();
    window.destroy();
    return 0;
}
