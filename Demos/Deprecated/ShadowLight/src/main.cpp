/** ****************************************************************************
  ShadowLightDemo - tests Light, RenderTexture depth buffers, shadow mapping and
  light auto-constants.

  An animated spotlight orbits a simple scene (floor + cube + sphere). The
  scene is first rendered from the light's viewpoint into a 1024x1024 depth
  RenderTexture, then the final pass compares each fragment against that shadow
  map. A small debug view in the corner shows the live shadow map.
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

#pragma pack(push, 1)
struct VertexPT
{
    float x, y, z;
    float u, v;
};
#pragma pack(pop)

SubMesh* makeDebugQuad(Mesh* mesh)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 4;
    sm->indexData->indexCount = 6;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, offsetof(VertexPT, x), VET_FLOAT3, VES_POSITION);
    decl->addElement(0, offsetof(VertexPT, u), VET_FLOAT2, VES_TEXTURE_COORDINATES, 0);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 4, HBU_STATIC);
    vb->lock();
    VertexPT* v = static_cast<VertexPT*>(vb->getDataPtr());
    v[0] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    v[1] = { 1.0f, 0.0f, 0.0f, 1.0f, 0.0f };
    v[2] = { 1.0f, 1.0f, 0.0f, 1.0f, 1.0f };
    v[3] = { 0.0f, 1.0f, 0.0f, 0.0f, 1.0f };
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
    if (!window.create("ShadowLightDemo - Aurora Light + ShadowMap", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }
    FileSystem::getSingleton().addSearchPath("shaders");
    FileSystem::getSingleton().addSearchPath("Demos/ShadowLight/shaders");
    FileSystem::getSingleton().addSearchPath("../Demos/ShadowLight/shaders");

    RenderSystem renderSystem;
    if (!renderSystem.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;
    renderSystem.setClearColor(0.03f, 0.03f, 0.05f, 1.0f);

    GpuProgramManager::getSingleton().createProgram("shadowmap_vs",
        FileSystem::getSingleton().readText("shadowmap.vert"), GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("shadowmap_fs",
        FileSystem::getSingleton().readText("shadowmap.frag"), GpuProgram::FRAGMENT_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("scene_vs",
        FileSystem::getSingleton().readText("scene.vert"), GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("scene_fs",
        FileSystem::getSingleton().readText("scene.frag"), GpuProgram::FRAGMENT_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("debug_vs",
        FileSystem::getSingleton().readText("debug.vert"), GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("debug_fs",
        FileSystem::getSingleton().readText("debug.frag"), GpuProgram::FRAGMENT_PROGRAM);

    Material* shadowMat = MaterialManager::getSingleton().create("ShadowMap");
    Pass* shadowPass = shadowMat->createTechnique()->createPass();
    shadowPass->setVertexProgram("shadowmap_vs");
    shadowPass->setFragmentProgram("shadowmap_fs");
    shadowPass->setDepthWrite(true);
    shadowPass->setDepthCheck(true);
    shadowPass->setCullingMode(CULL_CLOCKWISE);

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

    Material* debugMat = MaterialManager::getSingleton().create("ShadowDebug");
    Pass* debugPass = debugMat->createTechnique()->createPass();
    debugPass->setVertexProgram("debug_vs");
    debugPass->setFragmentProgram("debug_fs");
    debugPass->setDepthWrite(false);
    debugPass->setDepthCheck(false);
    debugPass->setCullingMode(CULL_NONE);
    debugPass->addTextureUnit(0, nullptr, "uShadowMap");

    RenderTexture* shadowRTT = RenderTextureManager::getSingleton().createManual(
        "ShadowMapRTT", 1024, 1024, PF_R8G8B8A8, true);
    if (!shadowRTT)
    {
        Log::error("Failed to create shadow render texture");
        return 1;
    }
    scenePass->addTextureUnit(0, shadowRTT->getDepthTexture(), "uShadowMap");
    debugPass->addTextureUnit(0, shadowRTT->getDepthTexture(), "uShadowMap");

    Light light(LT_SPOT);
    light.setDiffuseColour(1.0f, 0.95f, 0.85f);
    light.setAttenuation(50.0f, 1.0f, 0.0f, 0.0f);
    light.setSpotlightAngles(35.0f, 45.0f);
    renderSystem.addLight(&light);

    Mesh* sceneMesh = MeshManager::getSingleton().createManual("shadowScene");
    SubMesh* floor = makeBox(sceneMesh, Vec3(-5.0f, -0.1f, -5.0f), Vec3(5.0f, 0.0f, 5.0f));
    SubMesh* cube  = makeBox(sceneMesh, Vec3(-1.0f, 0.0f, -1.0f), Vec3(1.0f, 2.0f, 1.0f));
    SubMesh* sphere = makeSphere(sceneMesh, 0.9f, 16, 24);
    SubMesh* lightGizmo = makeBox(sceneMesh, Vec3(-0.15f, -0.15f, -0.15f), Vec3(0.15f, 0.15f, 0.15f));
    SubMesh* debugQuad = makeDebugQuad(sceneMesh);

    Camera camera;
    camera.setPosition(Vec3(5.0f, 4.0f, 8.0f));
    camera.lookAt(Vec3(0.0f, 0.8f, 0.0f));
    camera.setFOV(55.0f);
    camera.setNearClip(0.1f);
    camera.setFarClip(100.0f);
    CameraMan cameraMan(&camera);
    cameraMan.setMoveSpeed(4.0f);

    Camera lightCamera;
    lightCamera.setFOV(50.0f);
    lightCamera.setNearClip(0.5f);
    lightCamera.setFarClip(40.0f);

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

        // ----- Animate spotlight -----
        float lightRadius = 7.0f;
        float lightHeight = 5.5f + sinf(time * 0.6f) * 1.5f;
        Vec3 lightPos(cosf(time * 0.5f) * lightRadius, lightHeight,
                      sinf(time * 0.5f) * lightRadius);
        Vec3 lightTarget(0.0f, 0.0f, 0.0f);
        Vec3 lightDir = (lightTarget - lightPos).normalized();
        light.setPosition(lightPos);
        light.setDirection(lightDir);

        lightCamera.setPosition(lightPos);
        lightCamera.lookAt(lightTarget);

        Mat4 lightProj = lightCamera.getProjectionMatrix(1.0f);
        Mat4 lightView = lightCamera.getViewMatrix();
        Mat4 lightViewProj = lightProj * lightView;
        scenePass->getFragmentProgramParameters()->setNamedConstant("uLightViewProj",
            lightViewProj.x, 16);

        // ----- Shadow map pass -----
        renderSystem.setRenderTarget(shadowRTT);
        renderSystem.setViewport(0, 0, shadowRTT->getWidth(), shadowRTT->getHeight());
        renderSystem.setClearColor(1.0f, 1.0f, 1.0f, 1.0f);
        renderSystem.clear();
        renderSystem.setProjection(lightProj);
        renderSystem.setView(lightView);

        renderSystem.setModel(Mat4());
        renderSystem.renderSubMesh(floor, shadowMat);
        renderSystem.setModel(Mat4::Translate(-0.8f, 0.0f, 0.5f));
        renderSystem.renderSubMesh(cube, shadowMat);
        renderSystem.setModel(Mat4::Translate(1.2f, 0.9f, -0.8f));
        renderSystem.renderSubMesh(sphere, shadowMat);

        // ----- Main scene pass -----
        renderSystem.setRenderTarget(nullptr);
        renderSystem.setViewport(0, 0, width, height);
        renderSystem.setClearColor(0.03f, 0.03f, 0.05f, 1.0f);
        renderSystem.clear();
        renderSystem.setProjection(camera.getProjectionMatrix(width / static_cast<float>(height)));
        renderSystem.setView(camera.getViewMatrix());

        renderSystem.setModel(Mat4());
        renderSystem.renderSubMesh(floor, sceneMat);
        renderSystem.setModel(Mat4::Translate(-0.8f, 0.0f, 0.5f));
        renderSystem.renderSubMesh(cube, sceneMat);
        renderSystem.setModel(Mat4::Translate(1.2f, 0.9f, -0.8f));
        renderSystem.renderSubMesh(sphere, sceneMat);

        // Small yellow cube showing the light position
        scenePass->getFragmentProgramParameters()->setNamedConstant("uLightColor", 1.0f, 1.0f, 0.0f);
        renderSystem.setModel(Mat4::Translate(lightPos));
        renderSystem.renderSubMesh(lightGizmo, sceneMat);
        scenePass->getFragmentProgramParameters()->setNamedConstant("uLightColor", 1.0f, 0.95f, 0.85f);

        // Debug view of the shadow map in the bottom-right corner
        Mat4 ortho = Mat4::Ortho(0.0f, (float)width, 0.0f, (float)height, -1.0f, 1.0f);
        Mat4 quadModel = Mat4::Translate(width - 210.0f, 10.0f, 0.0f) * Mat4::Scale(200.0f, 200.0f, 1.0f);
        renderSystem.setProjection(ortho);
        renderSystem.setView(Mat4());
        renderSystem.setModel(quadModel);
        renderSystem.renderSubMesh(debugQuad, debugMat);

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
