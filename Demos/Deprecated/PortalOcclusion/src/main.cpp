/** ****************************************************************************
  PortalOcclusionDemo - tests HardwareOcclusionQuery.

  A large occluder stands in the centre of the scene. Three glowing portals are
  arranged around it. Each frame we run an occlusion query for each portal;
  only portals whose query reports >0 visible pixels render their far-side
  content. A 2D HUD shows the live result for each portal.
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/HardwareOcclusionQuery.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Batch.h"
#include "Aurora/FileSystem.h"
#include "Camera.h"
#include "CameraMan.h"
#include "SDLPlatformWindow.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cmath>

using namespace Aurora;
using Clock = std::chrono::steady_clock;

namespace
{

#pragma pack(push, 1)
struct VertexP
{
    float x, y, z;
};
#pragma pack(pop)

SubMesh* makeQuad(Mesh* mesh, float w, float h)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 4;
    sm->indexData->indexCount = 6;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, offsetof(VertexP, x), VET_FLOAT3, VES_POSITION);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 4, HBU_STATIC);
    vb->lock();
    VertexP* v = static_cast<VertexP*>(vb->getDataPtr());
    float hw = w * 0.5f;
    float hh = h * 0.5f;
    v[0] = { -hw, -hh, 0.0f };
    v[1] = {  hw, -hh, 0.0f };
    v[2] = {  hw,  hh, 0.0f };
    v[3] = { -hw,  hh, 0.0f };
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

SubMesh* makeBox(Mesh* mesh, const Vec3& minCorner, const Vec3& maxCorner)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 24;
    sm->indexData->indexCount = 36;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, offsetof(VertexP, x), VET_FLOAT3, VES_POSITION);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 24, HBU_STATIC);
    vb->lock();
    VertexP* v = static_cast<VertexP*>(vb->getDataPtr());

    float x0 = minCorner.x, x1 = maxCorner.x;
    float y0 = minCorner.y, y1 = maxCorner.y;
    float z0 = minCorner.z, z1 = maxCorner.z;

    v[0]  = { x1, y0, z0 };
    v[1]  = { x1, y1, z0 };
    v[2]  = { x1, y1, z1 };
    v[3]  = { x1, y0, z1 };
    v[4]  = { x0, y0, z1 };
    v[5]  = { x0, y1, z1 };
    v[6]  = { x0, y1, z0 };
    v[7]  = { x0, y0, z0 };
    v[8]  = { x0, y1, z0 };
    v[9]  = { x0, y1, z1 };
    v[10] = { x1, y1, z1 };
    v[11] = { x1, y1, z0 };
    v[12] = { x0, y0, z1 };
    v[13] = { x0, y0, z0 };
    v[14] = { x1, y0, z0 };
    v[15] = { x1, y0, z1 };
    v[16] = { x1, y0, z0 };
    v[17] = { x1, y1, z0 };
    v[18] = { x0, y1, z0 };
    v[19] = { x0, y0, z0 };
    v[20] = { x0, y0, z1 };
    v[21] = { x0, y1, z1 };
    v[22] = { x1, y1, z1 };
    v[23] = { x1, y0, z1 };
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

Mat4 billboardMatrix(const Vec3& pos, const Vec3& target, const Vec3& up)
{
    Vec3 f = (target - pos).normalized();
    Vec3 r = Vec3::Cross(up, f).normalized();
    Vec3 u = Vec3::Cross(f, r);

    Mat4 m;
    m.c[0][0] = r.x; m.c[1][0] = r.y; m.c[2][0] = r.z; m.c[3][0] = pos.x;
    m.c[0][1] = u.x; m.c[1][1] = u.y; m.c[2][1] = u.z; m.c[3][1] = pos.y;
    m.c[0][2] = f.x; m.c[1][2] = f.y; m.c[2][2] = f.z; m.c[3][2] = pos.z;
    m.c[0][3] = 0.0f; m.c[1][3] = 0.0f; m.c[2][3] = 0.0f; m.c[3][3] = 1.0f;
    return m;
}

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("PortalOcclusionDemo - Aurora HardwareOcclusionQuery", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }
    FileSystem::getSingleton().addSearchPath("shaders");
    FileSystem::getSingleton().addSearchPath("Demos/PortalOcclusion/shaders");
    FileSystem::getSingleton().addSearchPath("../Demos/PortalOcclusion/shaders");

    RenderSystem renderSystem;
    if (!renderSystem.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;
    renderSystem.setClearColor(0.02f, 0.02f, 0.04f, 1.0f);

    GpuProgramManager::getSingleton().createProgram("occluder_vs",
        FileSystem::getSingleton().readText("occluder.vert"), GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("occluder_fs",
        FileSystem::getSingleton().readText("occluder.frag"), GpuProgram::FRAGMENT_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("portal_vs",
        FileSystem::getSingleton().readText("portal.vert"), GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("portal_fs",
        FileSystem::getSingleton().readText("portal.frag"), GpuProgram::FRAGMENT_PROGRAM);

    Material* occluderMat = MaterialManager::getSingleton().create("Occluder");
    Pass* occluderPass = occluderMat->createTechnique()->createPass();
    occluderPass->setVertexProgram("occluder_vs");
    occluderPass->setFragmentProgram("occluder_fs");
    occluderPass->setDepthWrite(true);
    occluderPass->setDepthCheck(true);
    occluderPass->setCullingMode(CULL_CLOCKWISE);
    occluderPass->getFragmentProgramParameters()->setNamedConstant("uColor", 0.35f, 0.32f, 0.3f);

    Material* portalMat = MaterialManager::getSingleton().create("Portal");
    Pass* portalPass = portalMat->createTechnique()->createPass();
    portalPass->setVertexProgram("portal_vs");
    portalPass->setFragmentProgram("portal_fs");
    portalPass->setDepthWrite(false);
    portalPass->setDepthCheck(true);
    portalPass->setCullingMode(CULL_NONE);
    portalPass->setSceneBlending(SBF_SOURCE_ALPHA, SBF_ONE_MINUS_SOURCE_ALPHA);

    Material* contentMat = MaterialManager::getSingleton().create("PortalContent");
    Pass* contentPass = contentMat->createTechnique()->createPass();
    contentPass->setVertexProgram("portal_vs");
    contentPass->setFragmentProgram("portal_fs");
    contentPass->setDepthWrite(true);
    contentPass->setDepthCheck(true);
    contentPass->setCullingMode(CULL_CLOCKWISE);

    Material* floorMat = MaterialManager::getSingleton().create("Floor");
    Pass* floorPass = floorMat->createTechnique()->createPass();
    floorPass->setVertexProgram("portal_vs");
    floorPass->setFragmentProgram("portal_fs");
    floorPass->setDepthWrite(true);
    floorPass->setDepthCheck(true);
    floorPass->setCullingMode(CULL_CLOCKWISE);
    floorPass->getFragmentProgramParameters()->setNamedConstant("uColor", 0.18f, 0.18f, 0.22f);
    floorPass->getFragmentProgramParameters()->setNamedConstant("uAlpha", 1.0f);

    Mesh* mesh = MeshManager::getSingleton().createManual("portalScene");
    SubMesh* occluder = makeBox(mesh, Vec3(-1.2f, -1.5f, -1.2f), Vec3(1.2f, 1.5f, 1.2f));
    SubMesh* portalQuad = makeQuad(mesh, 2.5f, 3.5f);
    SubMesh* contentCube = makeBox(mesh, Vec3(-0.6f, -0.6f, -0.6f), Vec3(0.6f, 0.6f, 0.6f));
    SubMesh* floor = makeQuad(mesh, 16.0f, 16.0f);

    const int numPortals = 3;
    HardwareOcclusionQuery* queries[numPortals];
    for (int i = 0; i < numPortals; ++i)
        queries[i] = renderSystem.createOcclusionQuery();

    Camera camera;
    camera.setPosition(Vec3(0.0f, 2.5f, 9.0f));
    camera.lookAt(Vec3(0.0f, 0.5f, 0.0f));
    camera.setFOV(70.0f);
    CameraMan cameraMan(&camera);
    cameraMan.setMoveSpeed(4.0f);

    BatchRenderer batch;
    if (!batch.Init())
    {
        Log::error("BatchRenderer::Init failed");
        return 1;
    }
    batch.Resize(window.getWidth(), window.getHeight());

    bool visible[numPortals] = { false, false, false };
    float rotAngle = 0.0f;
    Clock::time_point last = Clock::now();

    while (window.isOpen())
    {
        Clock::time_point now = Clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        rotAngle += dt * 30.0f;

        window.pollEvents();
        if (window.isMinimized()) continue;

        cameraMan.update(dt, &window);

        int width = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;

        renderSystem.setViewport(0, 0, width, height);
        renderSystem.setProjection(camera.getProjectionMatrix(width / static_cast<float>(height)));
        renderSystem.setView(camera.getViewMatrix());
        renderSystem.setClearColor(0.06f, 0.06f, 0.10f, 1.0f);
        renderSystem.clear();

        // ----- Floor grid reference -----
        Mat4 floorModel = Mat4::Translate(0.0f, -1.6f, 0.0f) * Mat4::Rotate(Vec3(1.0f, 0.0f, 0.0f), -90.0f);
        renderSystem.setModel(floorModel);
        renderSystem.renderSubMesh(floor, floorMat);

        // ----- Render occluder first so it fills the depth buffer -----
        renderSystem.setModel(Mat4());
        renderSystem.renderSubMesh(occluder, occluderMat);

        // ----- Portal positions facing the camera origin -----
        Vec3 portalPos[numPortals];
        for (int i = 0; i < numPortals; ++i)
        {
            float ang = i * TwoPi / numPortals;
            portalPos[i] = Vec3(cosf(ang) * 4.5f, 0.0f, sinf(ang) * 4.5f);
        }

        // ----- Run occlusion queries for each portal -----
        for (int i = 0; i < numPortals; ++i)
        {
            Mat4 m = billboardMatrix(portalPos[i], Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f));
            queries[i]->beginOcclusionQuery();
            renderSystem.setModel(m);
            renderSystem.renderSubMesh(portalQuad, occluderMat); // writes depth, solid
            queries[i]->endOcclusionQuery();

            unsigned int pixels = 0;
            visible[i] = queries[i]->pullOcclusionQuery(pixels);
        }

        // ----- Render glowing portal frames (always visible) -----
        Vec3 portalColors[numPortals] = {
            Vec3(1.0f, 0.2f, 0.2f),
            Vec3(0.2f, 1.0f, 0.3f),
            Vec3(0.2f, 0.5f, 1.0f),
        };
        for (int i = 0; i < numPortals; ++i)
        {
            portalPass->getFragmentProgramParameters()->setNamedConstant("uColor",
                portalColors[i].x, portalColors[i].y, portalColors[i].z);
            portalPass->getFragmentProgramParameters()->setNamedConstant("uAlpha", 0.55f);
            Mat4 m = billboardMatrix(portalPos[i], Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f));
            renderSystem.setModel(m);
            renderSystem.renderSubMesh(portalQuad, portalMat);
        }

        // ----- Render portal contents only when the portal is visible -----
        Vec3 contentColors[numPortals] = {
            Vec3(1.0f, 0.4f, 0.4f),
            Vec3(0.4f, 1.0f, 0.5f),
            Vec3(0.4f, 0.6f, 1.0f),
        };
        for (int i = 0; i < numPortals; ++i)
        {
            Vec3 fwd = (portalPos[i] * -1.0f).normalized();
            Vec3 contentPos = portalPos[i] + fwd * 2.0f;
            Mat4 m = Mat4::Translate(contentPos);
            m.rotate(rotAngle * (i + 1) * 0.5f, Vec3(0.0f, 1.0f, 0.0f));

            if (visible[i])
            {
                // Fully visible: bright solid cube
                contentPass->getFragmentProgramParameters()->setNamedConstant("uColor",
                    contentColors[i].x, contentColors[i].y, contentColors[i].z);
                contentPass->getFragmentProgramParameters()->setNamedConstant("uAlpha", 1.0f);
                renderSystem.setModel(m);
                renderSystem.renderSubMesh(contentCube, contentMat);
            }
            else
            {
                // Hidden/occluded: faint wireframe-like ghost cube so the portal location is never empty
                contentPass->getFragmentProgramParameters()->setNamedConstant("uColor",
                    contentColors[i].x * 0.25f, contentColors[i].y * 0.25f, contentColors[i].z * 0.25f);
                contentPass->getFragmentProgramParameters()->setNamedConstant("uAlpha", 0.18f);
                contentPass->setSceneBlending(SBF_SOURCE_ALPHA, SBF_ONE_MINUS_SOURCE_ALPHA);
                renderSystem.setModel(m);
                renderSystem.renderSubMesh(contentCube, contentMat);
                contentPass->setSceneBlending(SBF_ONE, SBF_ZERO); // restore opaque blending
            }
        }

        // ----- HUD -----
        Mat4 ortho = Mat4::Ortho(0.0f, (float)width, (float)height, 0.0f, -1.0f, 1.0f);
        batch.SetProjection(ortho);
        batch.SetDepthTest(false);
        batch.SetDepthWrite(false);
        batch.SetBlend(true);
        batch.SetCullFace(false);
        batch.SetDefault3DState();
        batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
        batch.DrawText(10.0f, 10.0f, 16.0f, "PortalOcclusionDemo - move camera to hide/show portals behind cube");

        for (int i = 0; i < numPortals; ++i)
        {
            char buf[64];
            snprintf(buf, sizeof(buf), "Portal %d: %s", i + 1, visible[i] ? "VISIBLE" : "HIDDEN");
            batch.SetColor((unsigned char)(visible[i] ? 100 : 255),
                           (unsigned char)(visible[i] ? 255 : 100),
                           (unsigned char)100,
                           (unsigned char)255);
            batch.DrawText(10.0f, 36.0f + i * 20.0f, 14.0f, buf);
        }

        // Debug grid on the floor (XZ at y = -1.6)
        batch.SetColor((unsigned char)60, (unsigned char)60, (unsigned char)75, (unsigned char)255);
        batch.DrawWireGrid(-1.6f, 10.0f, 20);
        batch.DrawRenderBatch();

        window.swapBuffers();
    }

    batch.Shutdown();
    MaterialManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    renderSystem.shutdown();
    window.destroy();
    return 0;
}
