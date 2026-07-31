/** ****************************************************************************
  NormalMapDemo - exercises VES_TANGENT + MeshManager::generateTangents().

  A large flat quad and a box are shown side by side, both with a procedurally
  generated sinusoidal normal map (no file loading needed).  A second pair of
  the same objects WITHOUT normal mapping is shown to the right for comparison.
  An orbiting point light reveals the per-pixel bump detail.

  The main things this stresses:
    * generateTangents() actually produces correct TBN vectors
    * The nm.vert TBN construction (Gram-Schmidt re-orthogonalisation)
    * VES_TANGENT at attribute location 8 going through the vertex pipeline
    * Texture creation from CPU data (Texture::createFromData)

  Keys: WASD = move  |  N = toggle normal map  |  L = toggle light orbit
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Texture.h"
#include "Aurora/Light.h"
#include "Aurora/Batch.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Platform/Input.h"
#include "Camera.h"
#include "CameraMan.h"
#include "SDLPlatformWindow.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <vector>

using namespace Aurora;
using Clock = std::chrono::steady_clock;

namespace
{

static const float Pi = 3.14159265f;

#pragma pack(push, 1)
struct VertexPNUT
{
    float x,y,z;   // VES_POSITION
    float nx,ny,nz; // VES_NORMAL
    float u,v;      // VES_TEXTURE_COORDINATES(0)
    // VES_TANGENT will be filled by generateTangents()
};
#pragma pack(pop)

// Flat quad in XZ plane, y=0, facing +Y.  UVs tiled 'tiles' times.
SubMesh* makeQuad(Mesh* mesh, float halfSize, float tiles)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 4;
    sm->indexData->indexCount   = 6;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, offsetof(VertexPNUT, x),  VET_FLOAT3, VES_POSITION);
    decl->addElement(0, offsetof(VertexPNUT, nx), VET_FLOAT3, VES_NORMAL);
    decl->addElement(0, offsetof(VertexPNUT, u),  VET_FLOAT2, VES_TEXTURE_COORDINATES, 0);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 4, HBU_STATIC);
    vb->lock();
    VertexPNUT* v = static_cast<VertexPNUT*>(vb->getDataPtr());
    float h = halfSize;
    v[0]={-h,0,-h, 0,1,0, 0,0};
    v[1]={ h,0,-h, 0,1,0, tiles,0};
    v[2]={ h,0, h, 0,1,0, tiles,tiles};
    v[3]={-h,0, h, 0,1,0, 0,tiles};
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT, 6, HBU_STATIC);
    ib->lock();
    uint16_t* idx = static_cast<uint16_t*>(ib->getDataPtr());
    idx[0]=0; idx[1]=1; idx[2]=2; idx[3]=0; idx[4]=2; idx[5]=3;
    ib->unlock();
    sm->indexData->indexBuffer = ib;
    return sm;
}

// Box face pointing +Z, centred at origin, for a wall-like surface
SubMesh* makeWall(Mesh* mesh, float w, float h)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 4;
    sm->indexData->indexCount   = 6;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, offsetof(VertexPNUT, x),  VET_FLOAT3, VES_POSITION);
    decl->addElement(0, offsetof(VertexPNUT, nx), VET_FLOAT3, VES_NORMAL);
    decl->addElement(0, offsetof(VertexPNUT, u),  VET_FLOAT2, VES_TEXTURE_COORDINATES, 0);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 4, HBU_STATIC);
    vb->lock();
    VertexPNUT* v = static_cast<VertexPNUT*>(vb->getDataPtr());
    float hw = w*0.5f, hh = h*0.5f;
    v[0]={-hw,-hh,0, 0,0,1, 0,0};
    v[1]={ hw,-hh,0, 0,0,1, 1,0};
    v[2]={ hw, hh,0, 0,0,1, 1,1};
    v[3]={-hw, hh,0, 0,0,1, 0,1};
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT, 6, HBU_STATIC);
    ib->lock();
    uint16_t* idx = static_cast<uint16_t*>(ib->getDataPtr());
    idx[0]=0; idx[1]=1; idx[2]=2; idx[3]=0; idx[4]=2; idx[5]=3;
    ib->unlock();
    sm->indexData->indexBuffer = ib;
    return sm;
}

// Procedural sinusoidal bump normal map: height = sin(u*freq)*sin(v*freq)
Texture* makeProceduralNormalMap(int size, float freq)
{
    std::vector<uint8_t> data(size * size * 4);
    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            float u = x / (float)(size - 1);
            float v = y / (float)(size - 1);
            float su = std::sin(u * freq * Pi);
            float sv = std::sin(v * freq * Pi);
            float cu = std::cos(u * freq * Pi);
            float cv = std::cos(v * freq * Pi);
            // partial derivatives of height = su*sv
            float dhdx = cu * sv * freq * Pi / size;
            float dhdy = su * cv * freq * Pi / size;
            float scale = 4.0f; // bump height amplifier
            float nx = -dhdx * scale;
            float ny = -dhdy * scale;
            float nz = 1.0f;
            float len = std::sqrt(nx*nx + ny*ny + nz*nz);
            nx /= len; ny /= len; nz /= len;
            int idx4 = 4*(y*size + x);
            data[idx4+0] = (uint8_t)((nx + 1.0f) * 0.5f * 255.0f + 0.5f);
            data[idx4+1] = (uint8_t)((ny + 1.0f) * 0.5f * 255.0f + 0.5f);
            data[idx4+2] = (uint8_t)((nz + 1.0f) * 0.5f * 255.0f + 0.5f);
            data[idx4+3] = 255;
        }
    }
    Texture* tex = TextureManager::getSingleton().createManual("nm_proc");
    tex->loadFromMemory(size, size, PF_R8G8B8A8, data.data());
    return tex;
}

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("NormalMapDemo - N:toggle normalmap  L:toggle orbit  WASD:move", 1280, 720, true))
    {
        Log::error("Failed to create window");
        return 1;
    }

    RenderSystem rs;
    if (!rs.initialize(window.getWidth(), window.getHeight(), true))
        return 1;

    FileSystem::getSingleton().addSearchPath("shaders");

    // ----- Normal-mapped material -----
    auto nmVs = FileSystem::getSingleton().readText("nm.vert");
    auto nmFs = FileSystem::getSingleton().readText("nm.frag");
    // ----- Flat-lit (reference) material - reuse lit.vert/frag -----
    auto litVs = FileSystem::getSingleton().readText("lit.vert");
    auto litFs = FileSystem::getSingleton().readText("lit.frag");
    if (nmVs.empty() || nmFs.empty() || litVs.empty() || litFs.empty())
    {
        Log::error("NormalMapDemo: failed to load shaders");
        return 1;
    }

    GpuProgramManager::getSingleton().createProgram("nm_vs",  nmVs,  GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("nm_fs",  nmFs,  GpuProgram::FRAGMENT_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("nm_lit_vs", litVs, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("nm_lit_fs", litFs, GpuProgram::FRAGMENT_PROGRAM);

    Material* nmMat = MaterialManager::getSingleton().create("NM_Normal");
    Pass* nmPass = nmMat->createTechnique()->createPass();
    nmPass->setVertexProgram("nm_vs");
    nmPass->setFragmentProgram("nm_fs");
    nmPass->setDepthWrite(true); nmPass->setDepthCheck(true);
    nmPass->setCullingMode(CULL_NONE); // quads visible from both sides
    nmPass->addTextureUnit(0, nullptr, "uNormalMap");
    nmPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightCount",       ACT_LIGHT_COUNT);
    nmPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightPosition[0]", ACT_LIGHT_POSITION, 0);
    nmPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightDiffuse[0]",  ACT_LIGHT_DIFFUSE_COLOUR, 0);
    nmPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightAttenuation[0]", ACT_LIGHT_ATTENUATION, 0);

    Material* litMat = MaterialManager::getSingleton().create("NM_Flat");
    Pass* litPass = litMat->createTechnique()->createPass();
    litPass->setVertexProgram("nm_lit_vs");
    litPass->setFragmentProgram("nm_lit_fs");
    litPass->setDepthWrite(true); litPass->setDepthCheck(true);
    litPass->setCullingMode(CULL_NONE);
    litPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightCount",       ACT_LIGHT_COUNT);
    litPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightPosition[0]", ACT_LIGHT_POSITION, 0);
    litPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightDiffuse[0]",  ACT_LIGHT_DIFFUSE_COLOUR, 0);
    litPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightAttenuation[0]", ACT_LIGHT_ATTENUATION, 0);

    // ----- Geometry -----
    Mesh* mesh = MeshManager::getSingleton().createManual("nmScene");

    // Left pair: normal-mapped (quad + wall)
    SubMesh* floorNM = makeQuad(mesh, 5.0f, 4.0f);
    SubMesh* wallNM  = makeWall(mesh, 8.0f, 6.0f);

    // Right pair: flat-lit reference
    SubMesh* floorFlat = makeQuad(mesh, 5.0f, 4.0f);
    SubMesh* wallFlat  = makeWall(mesh, 8.0f, 6.0f);

    // Generate tangents on the normal-mapped submeshes
    bool tanFloor = MeshManager::getSingleton().generateTangents(floorNM);
    bool tanWall  = MeshManager::getSingleton().generateTangents(wallNM);
    Log::info("NormalMapDemo: generateTangents floor=%s wall=%s",
        tanFloor?"ok":"FAIL", tanWall?"ok":"FAIL");

    // ----- Normal map texture -----
    Texture* normalMap = makeProceduralNormalMap(256, 8.0f);
    nmPass->setTextureUnitTexture(0, normalMap);

    // ----- Light -----
    Light light(LT_POINT);
    light.setDiffuseColour(1.0f, 0.95f, 0.85f);
    light.setAttenuation(200.0f, 1.0f, 0.05f, 0.002f);
    rs.addLight(&light);

    // ----- Camera -----
    Camera camera;
    camera.setPosition(Vec3(0.0f, 8.0f, 18.0f));
    camera.lookAt(Vec3(0.0f, 1.0f, 0.0f));
    camera.setFOV(55.0f);
    CameraMan cameraMan(&camera);
    cameraMan.setMoveSpeed(10.0f);

    BatchRenderer batch;
    if (!batch.Init()) return 1;
    batch.Resize(window.getWidth(), window.getHeight());

    bool useNormalMap  = true;
    bool orbitLight    = true;

    Log::info("NormalMapDemo: N=toggle normalmap  L=toggle orbit  WASD=move");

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

        if (Input::IsKeyPressed(KEY_N)) { useNormalMap = !useNormalMap; Log::info("normal map: %s", useNormalMap?"on":"off"); }
        if (Input::IsKeyPressed(KEY_L)) { orbitLight   = !orbitLight; }

        int width = window.getWidth(), height = window.getHeight();
        if (height <= 0) continue;

        if (orbitLight)
        {
            float r = 7.0f;
            light.setPosition(Vec3(cosf(time*0.8f)*r, 4.0f + sinf(time*0.5f)*2.0f, sinf(time*0.8f)*r));
        }

        rs.setViewport(0, 0, width, height);
        rs.setProjection(camera.getProjectionMatrix(width/(float)height));
        rs.setView(camera.getViewMatrix());
        rs.setClearColor(0.06f, 0.06f, 0.08f, 1.0f);
        rs.clear();
        rs.setRenderTarget(nullptr);

        Vec3 stoneAlbedo(0.60f, 0.55f, 0.48f);

        // Left pair: normal-mapped
        Material* mat = useNormalMap ? nmMat : litMat;
        Pass*     pss = useNormalMap ? nmPass : litPass;

        pss->getFragmentProgramParameters()->setNamedConstant("uAlbedo", stoneAlbedo.x, stoneAlbedo.y, stoneAlbedo.z);
        rs.setModel(Mat4::Translate(-7.0f, 0.0f, 0.0f));
        rs.renderSubMesh(floorNM, mat);

        rs.setModel(Mat4::Translate(-7.0f, 3.0f, -4.0f));
        rs.renderSubMesh(wallNM, mat);

        // Right pair: always flat-lit (reference, shows diff vs normal map)
        litPass->getFragmentProgramParameters()->setNamedConstant("uAlbedo", stoneAlbedo.x, stoneAlbedo.y, stoneAlbedo.z);
        rs.setModel(Mat4::Translate(7.0f, 0.0f, 0.0f));
        rs.renderSubMesh(floorFlat, litMat);

        rs.setModel(Mat4::Translate(7.0f, 3.0f, -4.0f));
        rs.renderSubMesh(wallFlat, litMat);

        // HUD
        static float fpsAcc = 0; static int fpsN = 0; static float fps = 0;
        fpsAcc += dt; fpsN++;
        if (fpsAcc >= 0.5f) { fps = fpsN / fpsAcc; fpsAcc = 0; fpsN = 0; }

        Mat4 ortho = Mat4::Ortho(0,(float)width,(float)height,0,-1,1);
        batch.SetProjection(ortho);
        batch.SetDepthTest(false); batch.SetDepthWrite(false);
        batch.SetBlend(true); batch.SetCullFace(false);
        batch.BeginFrame();
        batch.SetColor((unsigned char)255,(unsigned char)255,(unsigned char)255,(unsigned char)255);
        char buf[128];
        snprintf(buf, sizeof(buf), "FPS:%.1f  [N] NormalMap:%s (left)  [L] Orbit:%s  flat-lit=right",
            fps, useNormalMap?"ON":"OFF", orbitLight?"ON":"OFF");
        batch.DrawText(10.0f, 10.0f, 14.0f, buf);
        batch.EndFrame();
        batch.DrawRenderBatch();

        window.swapBuffers();
    }

    batch.Shutdown();
    rs.removeLight(&light);
    normalMap->release();
    MaterialManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    TextureManager::getSingleton().removeAll();
    rs.shutdown();
    window.destroy();
    return 0;
}
