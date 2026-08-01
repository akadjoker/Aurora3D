/** ****************************************************************************
  StainedGlassDemo - tests RenderQueue, ForwardPipeline, transparent sorting
  and multi-pass materials.

  A minimalist cathedral interior: opaque floor, back wall and two pillars;
  several stained-glass planes rendered with a two-pass material
  (alpha blend base + additive glow).
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/RenderQueue.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Camera.h"
#include "CameraMan.h"
#include "SDLPlatformWindow.h"

#include <chrono>
#include <cstdint>
#include <cstddef>

using namespace Aurora;
using Clock = std::chrono::steady_clock;

namespace
{

#pragma pack(push, 1)
struct ColoredVertex
{
    float x, y, z;
    float nx, ny, nz;
    uint8_t r, g, b, a;
};
#pragma pack(pop)

SubMesh* makeQuad(Mesh* mesh, const Vec3& center, const Vec3& right, const Vec3& up,
                  const Vec4& color, bool vertical = true)
{
    (void)vertical;
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 4;
    sm->indexData->indexCount = 6;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, offsetof(ColoredVertex, x),  VET_FLOAT3, VES_POSITION);
    decl->addElement(0, offsetof(ColoredVertex, nx), VET_FLOAT3, VES_NORMAL);
    decl->addElement(0, offsetof(ColoredVertex, r), VET_UBYTE4, VES_COLOR);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 4, HBU_STATIC);
    vb->lock();
    ColoredVertex* v = static_cast<ColoredVertex*>(vb->getDataPtr());

    Vec3 n = Vec3::Cross(right, up).normalized();
    Vec3 p0 = center - right * 0.5f - up * 0.5f;
    Vec3 p1 = center + right * 0.5f - up * 0.5f;
    Vec3 p2 = center + right * 0.5f + up * 0.5f;
    Vec3 p3 = center - right * 0.5f + up * 0.5f;

    v[0] = { p0.x, p0.y, p0.z, n.x, n.y, n.z, (uint8_t)color.x, (uint8_t)color.y, (uint8_t)color.z, (uint8_t)color.w };
    v[1] = { p1.x, p1.y, p1.z, n.x, n.y, n.z, (uint8_t)color.x, (uint8_t)color.y, (uint8_t)color.z, (uint8_t)color.w };
    v[2] = { p2.x, p2.y, p2.z, n.x, n.y, n.z, (uint8_t)color.x, (uint8_t)color.y, (uint8_t)color.z, (uint8_t)color.w };
    v[3] = { p3.x, p3.y, p3.z, n.x, n.y, n.z, (uint8_t)color.x, (uint8_t)color.y, (uint8_t)color.z, (uint8_t)color.w };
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

SubMesh* makeBox(Mesh* mesh, const Vec3& minCorner, const Vec3& maxCorner, const Vec4& color)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 24;
    sm->indexData->indexCount = 36;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, offsetof(ColoredVertex, x),  VET_FLOAT3, VES_POSITION);
    decl->addElement(0, offsetof(ColoredVertex, nx), VET_FLOAT3, VES_NORMAL);
    decl->addElement(0, offsetof(ColoredVertex, r), VET_UBYTE4, VES_COLOR);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 24, HBU_STATIC);
    vb->lock();
    ColoredVertex* v = static_cast<ColoredVertex*>(vb->getDataPtr());

    float x0 = minCorner.x, x1 = maxCorner.x;
    float y0 = minCorner.y, y1 = maxCorner.y;
    float z0 = minCorner.z, z1 = maxCorner.z;
    uint8_t r = color.x, g = color.y, b = color.z, a = color.w;

    // +X
    v[0]  = { x1, y0, z0,  1, 0, 0, r, g, b, a };
    v[1]  = { x1, y1, z0,  1, 0, 0, r, g, b, a };
    v[2]  = { x1, y1, z1,  1, 0, 0, r, g, b, a };
    v[3]  = { x1, y0, z1,  1, 0, 0, r, g, b, a };
    // -X
    v[4]  = { x0, y0, z1, -1, 0, 0, r, g, b, a };
    v[5]  = { x0, y1, z1, -1, 0, 0, r, g, b, a };
    v[6]  = { x0, y1, z0, -1, 0, 0, r, g, b, a };
    v[7]  = { x0, y0, z0, -1, 0, 0, r, g, b, a };
    // +Y
    v[8]  = { x0, y1, z0,  0, 1, 0, r, g, b, a };
    v[9]  = { x0, y1, z1,  0, 1, 0, r, g, b, a };
    v[10] = { x1, y1, z1,  0, 1, 0, r, g, b, a };
    v[11] = { x1, y1, z0,  0, 1, 0, r, g, b, a };
    // -Y
    v[12] = { x0, y0, z1,  0,-1, 0, r, g, b, a };
    v[13] = { x0, y0, z0,  0,-1, 0, r, g, b, a };
    v[14] = { x1, y0, z0,  0,-1, 0, r, g, b, a };
    v[15] = { x1, y0, z1,  0,-1, 0, r, g, b, a };
    // +Z
    v[16] = { x1, y0, z0,  0, 0, 1, r, g, b, a };
    v[17] = { x1, y1, z0,  0, 0, 1, r, g, b, a };
    v[18] = { x0, y1, z0,  0, 0, 1, r, g, b, a };
    v[19] = { x0, y0, z0,  0, 0, 1, r, g, b, a };
    // -Z
    v[20] = { x0, y0, z1,  0, 0,-1, r, g, b, a };
    v[21] = { x0, y1, z1,  0, 0,-1, r, g, b, a };
    v[22] = { x1, y1, z1,  0, 0,-1, r, g, b, a };
    v[23] = { x1, y0, z1,  0, 0,-1, r, g, b, a };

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

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("StainedGlassDemo - Aurora RenderQueue", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }

    FileSystem::getSingleton().addSearchPath("shaders");
    FileSystem::getSingleton().addSearchPath("Demos/StainedGlass/shaders");
    FileSystem::getSingleton().addSearchPath("../Demos/StainedGlass/shaders");

    RenderSystem renderSystem;
    if (!renderSystem.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;
    renderSystem.setClearColor(0.03f, 0.03f, 0.06f, 1.0f);

    GpuProgramManager::getSingleton().createProgram("glass_vs",
        FileSystem::getSingleton().readText("glass.vert"), GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("glass_fs",
        FileSystem::getSingleton().readText("glass.frag"), GpuProgram::FRAGMENT_PROGRAM);

    Material* opaqueMat = MaterialManager::getSingleton().create("Opaque");
    Pass* opaquePass = opaqueMat->createTechnique()->createPass();
    opaquePass->setVertexProgram("glass_vs");
    opaquePass->setFragmentProgram("glass_fs");
    opaquePass->setDepthWrite(true);
    opaquePass->setDepthCheck(true);
    opaquePass->setCullingMode(CULL_CLOCKWISE);
    opaquePass->getFragmentProgramParameters()->setNamedConstant("uLightDir", 0.2f, -0.8f, 0.4f);

    Material* glassMat = MaterialManager::getSingleton().create("StainedGlass");
    Technique* glassTech = glassMat->createTechnique();

    // Base pass: tinted, alpha blended
    Pass* basePass = glassTech->createPass();
    basePass->setVertexProgram("glass_vs");
    basePass->setFragmentProgram("glass_fs");
    basePass->setDepthWrite(false);
    basePass->setDepthCheck(true);
    basePass->setCullingMode(CULL_NONE);
    basePass->setSceneBlending(SBF_SOURCE_ALPHA, SBF_ONE_MINUS_SOURCE_ALPHA);
    basePass->getFragmentProgramParameters()->setNamedConstant("uLightDir", 0.2f, -0.8f, 0.4f);

    // Glow pass: additive brightness
    Pass* glowPass = glassTech->createPass();
    glowPass->setVertexProgram("glass_vs");
    glowPass->setFragmentProgram("glass_fs");
    glowPass->setDepthWrite(false);
    glowPass->setDepthCheck(true);
    glowPass->setCullingMode(CULL_NONE);
    glowPass->setSceneBlending(SBF_ONE, SBF_ONE);
    glowPass->getFragmentProgramParameters()->setNamedConstant("uLightDir", 0.2f, -0.8f, 0.4f);

    Mesh* mesh = MeshManager::getSingleton().createManual("cathedral");

    // Opaque architecture
    SubMesh* floor = makeBox(mesh, Vec3(-6.0f, -0.2f, -6.0f), Vec3(6.0f, 0.0f, 6.0f), Vec4(120, 110, 95, 255));
    SubMesh* backWall = makeBox(mesh, Vec3(-6.0f, 0.0f, -6.2f), Vec3(6.0f, 6.0f, -6.0f), Vec4(90, 85, 80, 255));
    SubMesh* leftPillar = makeBox(mesh, Vec3(-5.5f, 0.0f, -6.0f), Vec3(-4.5f, 6.0f, 2.0f), Vec4(100, 95, 90, 255));
    SubMesh* rightPillar = makeBox(mesh, Vec3(4.5f, 0.0f, -6.0f), Vec3(5.5f, 6.0f, 2.0f), Vec4(100, 95, 90, 255));

    // Stained-glass panels (transparent) between pillars
    Vec4 colors[] = {
        Vec4(200,  60,  60, 140),
        Vec4( 60, 200,  60, 140),
        Vec4( 60,  60, 200, 140),
        Vec4(220, 200,  60, 140),
        Vec4(200,  60, 200, 140),
    };
    const int numPanels = 5;
    SubMesh* panels[numPanels];
    for (int i = 0; i < numPanels; ++i)
    {
        float z = -4.0f + i * 1.3f;
        panels[i] = makeQuad(mesh, Vec3(0.0f, 3.0f, z), Vec3(3.8f, 0.0f, 0.0f), Vec3(0.0f, 2.2f, 0.0f), colors[i]);
    }

    Camera camera;
    camera.setPosition(Vec3(0.0f, 2.5f, 8.0f));
    camera.lookAt(Vec3(0.0f, 2.5f, -2.0f));
    camera.setFOV(55.0f);
    CameraMan cameraMan(&camera);
    cameraMan.setMoveSpeed(4.0f);

    RenderQueue queue;
    Clock::time_point last = Clock::now();

    while (window.isOpen())
    {
        Clock::time_point now = Clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;

        window.pollEvents();
        if (window.isMinimized()) continue;

        cameraMan.update(dt, &window);

        int width = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;

        renderSystem.setViewport(0, 0, width, height);
        renderSystem.setProjection(camera.getProjectionMatrix(width / static_cast<float>(height)));
        renderSystem.setView(camera.getViewMatrix());
        renderSystem.clear();

        queue.clear();
        queue.addOpaque(floor, opaqueMat, Mat4());
        queue.addOpaque(backWall, opaqueMat, Mat4());
        queue.addOpaque(leftPillar, opaqueMat, Mat4());
        queue.addOpaque(rightPillar, opaqueMat, Mat4());

        for (int i = 0; i < numPanels; ++i)
            queue.addTransparent(panels[i], glassMat, Mat4());

        queue.sortTransparent(camera.getPosition());
        renderSystem.renderQueue(queue);

        window.swapBuffers();
    }

    MaterialManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    renderSystem.shutdown();
    window.destroy();
    return 0;
}
