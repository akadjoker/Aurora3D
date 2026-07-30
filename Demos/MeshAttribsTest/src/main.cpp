/** ****************************************************************************
  MeshAttribsTest - sanity-checks that VES_BLEND_WEIGHTS / VES_BLEND_INDICES
  (added this session for future skeletal skinning) coexist safely with every
  other vertex semantic in the render pipeline:

    * quad A (blue)  - pos+normal+uv0 only (baseline, no blend attributes)
    * quad B (red)   - pos+normal+uv0+blendWeights+blendIndices
    * quad C (green) - every single semantic at once (stresses
      VertexDeclaration::getAttribLocation()'s full location range
      0,1,2,3,4,8,9,10 in one VertexDeclaration/buffer)

  All three share one shader (which only reads pos/normal/uv0, exactly like
  production shaders will until a real skinning shader exists) and are drawn
  back-to-back every frame, so any vertex-attribute enable/disable leakage
  between differing VertexDeclarations shows up immediately as corrupted
  geometry or a glGetError().

  Also runs MeshManager::generateNormals()/generateTangents()/transform() on
  quads B and C once at startup, to confirm those utilities safely ignore the
  blend semantics (quad B has no VES_TANGENT, so generateTangents() must fail
  cleanly there; quad C has every element, so all three must succeed).
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/OpenGL.h"
#include "Aurora/RenderSystem.h"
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

const char* kVertexShader =
    "layout(location = 0) in vec3 aPos;\n"
    "layout(location = 1) in vec3 aNormal;\n"
    "layout(location = 3) in vec2 aTexCoord;\n"
    "uniform mat4 uProj;\n"
    "uniform mat4 uView;\n"
    "uniform mat4 uModel;\n"
    "out vec3 vNormal;\n"
    "void main()\n"
    "{\n"
    "    gl_Position = uProj * uView * uModel * vec4(aPos, 1.0);\n"
    "    vNormal = mat3(transpose(inverse(uModel))) * aNormal;\n"
    "}\n";

const char* kFragmentShader =
    "in vec3 vNormal;\n"
    "out vec4 FragColor;\n"
    "uniform vec3 uColor;\n"
    "void main()\n"
    "{\n"
    "    float ndl = max(dot(normalize(vNormal), normalize(vec3(0.3, 1.0, 0.5))), 0.15);\n"
    "    FragColor = vec4(uColor * ndl, 1.0);\n"
    "}\n";

#pragma pack(push, 1)
// Baseline layout: pos+normal+uv0 - identical to GrassApp's ground/grass vertex.
struct BasicVertex
{
    float x, y, z;
    float nx, ny, nz;
    float u, v;
};

// Adds the two new skinning semantics on top of BasicVertex.
struct WeightedVertex
{
    float x, y, z;
    float nx, ny, nz;
    float u, v;
    float w0, w1, w2, w3;      // VES_BLEND_WEIGHTS (VET_FLOAT4)
    uint8_t i0, i1, i2, i3;    // VES_BLEND_INDICES (VET_UBYTE4)
};

// Every single semantic at once.
struct FullVertex
{
    float x, y, z;             // VES_POSITION
    float nx, ny, nz;          // VES_NORMAL
    uint8_t r, g, b, a;        // VES_COLOR
    float u0, v0;              // VES_TEXTURE_COORDINATES(0)
    float u1, v1;              // VES_TEXTURE_COORDINATES(1)
    float tx, ty, tz;          // VES_TANGENT
    float w0, w1, w2, w3;      // VES_BLEND_WEIGHTS
    uint8_t i0, i1, i2, i3;    // VES_BLEND_INDICES
};
#pragma pack(pop)

// Fills a 2x2 quad's index buffer (0,1,2,0,2,3 - shared by all three quads).
void fillQuadIndices(SubMesh* sm)
{
    sm->indexData->indexCount = 6;
    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT, 6, HBU_STATIC);
    ib->lock();
    uint16_t* idx = static_cast<uint16_t*>(ib->getDataPtr());
    idx[0] = 0; idx[1] = 1; idx[2] = 2;
    idx[3] = 0; idx[4] = 2; idx[5] = 3;
    ib->unlock();
    sm->indexData->indexBuffer = ib;
}

SubMesh* makeBasicQuad(Mesh* mesh, float xOffset)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 4;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, offsetof(BasicVertex, x),  VET_FLOAT3, VES_POSITION);
    decl->addElement(0, offsetof(BasicVertex, nx), VET_FLOAT3, VES_NORMAL);
    decl->addElement(0, offsetof(BasicVertex, u),  VET_FLOAT2, VES_TEXTURE_COORDINATES, 0);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 4, HBU_STATIC);
    vb->lock();
    BasicVertex* v = static_cast<BasicVertex*>(vb->getDataPtr());
    v[0] = { xOffset - 1, -1, 0,  0, 0, 1,  0, 0 };
    v[1] = { xOffset + 1, -1, 0,  0, 0, 1,  1, 0 };
    v[2] = { xOffset + 1,  1, 0,  0, 0, 1,  1, 1 };
    v[3] = { xOffset - 1,  1, 0,  0, 0, 1,  0, 1 };
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    fillQuadIndices(sm);
    return sm;
}

SubMesh* makeWeightedQuad(Mesh* mesh, float xOffset)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 4;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, offsetof(WeightedVertex, x),  VET_FLOAT3, VES_POSITION);
    decl->addElement(0, offsetof(WeightedVertex, nx), VET_FLOAT3, VES_NORMAL);
    decl->addElement(0, offsetof(WeightedVertex, u),  VET_FLOAT2, VES_TEXTURE_COORDINATES, 0);
    decl->addElement(0, offsetof(WeightedVertex, w0), VET_FLOAT4, VES_BLEND_WEIGHTS);
    decl->addElement(0, offsetof(WeightedVertex, i0), VET_UBYTE4, VES_BLEND_INDICES);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 4, HBU_STATIC);
    vb->lock();
    WeightedVertex* v = static_cast<WeightedVertex*>(vb->getDataPtr());
    // Dummy but non-trivial values: fully weighted on "bone" 3, zero elsewhere.
    v[0] = { xOffset - 1, -1, 0,  0, 0, 1,  0, 0,  1, 0, 0, 0,  3, 0, 0, 0 };
    v[1] = { xOffset + 1, -1, 0,  0, 0, 1,  1, 0,  1, 0, 0, 0,  3, 0, 0, 0 };
    v[2] = { xOffset + 1,  1, 0,  0, 0, 1,  1, 1,  1, 0, 0, 0,  3, 0, 0, 0 };
    v[3] = { xOffset - 1,  1, 0,  0, 0, 1,  0, 1,  1, 0, 0, 0,  3, 0, 0, 0 };
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    fillQuadIndices(sm);
    return sm;
}

SubMesh* makeFullQuad(Mesh* mesh, float xOffset)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 4;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, offsetof(FullVertex, x),   VET_FLOAT3, VES_POSITION);
    decl->addElement(0, offsetof(FullVertex, nx),  VET_FLOAT3, VES_NORMAL);
    decl->addElement(0, offsetof(FullVertex, r),   VET_UBYTE4, VES_COLOR);
    decl->addElement(0, offsetof(FullVertex, u0),  VET_FLOAT2, VES_TEXTURE_COORDINATES, 0);
    decl->addElement(0, offsetof(FullVertex, u1),  VET_FLOAT2, VES_TEXTURE_COORDINATES, 1);
    decl->addElement(0, offsetof(FullVertex, tx),  VET_FLOAT3, VES_TANGENT);
    decl->addElement(0, offsetof(FullVertex, w0),  VET_FLOAT4, VES_BLEND_WEIGHTS);
    decl->addElement(0, offsetof(FullVertex, i0),  VET_UBYTE4, VES_BLEND_INDICES);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 4, HBU_STATIC);
    vb->lock();
    FullVertex* v = static_cast<FullVertex*>(vb->getDataPtr());
    v[0] = { xOffset - 1, -1, 0,  0, 0, 1,  255, 0, 0, 255,  0, 0,  1, 1,  1, 0, 0,  1, 0, 0, 0,  2, 0, 0, 0 };
    v[1] = { xOffset + 1, -1, 0,  0, 0, 1,  0, 255, 0, 255,  1, 0,  0, 1,  1, 0, 0,  1, 0, 0, 0,  2, 0, 0, 0 };
    v[2] = { xOffset + 1,  1, 0,  0, 0, 1,  0, 0, 255, 255,  1, 1,  0, 0,  1, 0, 0,  1, 0, 0, 0,  2, 0, 0, 0 };
    v[3] = { xOffset - 1,  1, 0,  0, 0, 1,  255, 255, 0, 255,  0, 1,  1, 1,  1, 0, 0,  1, 0, 0, 0,  2, 0, 0, 0 };
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    fillQuadIndices(sm);
    return sm;
}

// Drains glGetError(), logging every distinct error found since the last call.
void checkGLErrors(const char* where)
{
    GLenum err;
    while ((err = glGetError()) != GL_NO_ERROR)
        Log::error("MeshAttribsTest: GL error 0x%x at %s", err, where);
}

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("MeshAttribsTest", 1280, 720, /*debugContext=*/true))
    {
        Log::error("Failed to create window");
        return 1;
    }

    RenderSystem renderSystem;
    if (!renderSystem.initialize(window.getWidth(), window.getHeight(), /*enableGLDebug=*/true))
        return 1;
    renderSystem.setClearColor(0.08f, 0.08f, 0.1f, 1.0f);

    GpuProgramManager::getSingleton().createProgram("test_vs", kVertexShader, GpuProgram::VERTEX_PROGRAM);
    GpuProgramManager::getSingleton().createProgram("test_fs", kFragmentShader, GpuProgram::FRAGMENT_PROGRAM);

    Material* material = MaterialManager::getSingleton().create("TestMaterial");
    Pass* pass = material->createTechnique()->createPass();
    pass->setVertexProgram("test_vs");
    pass->setFragmentProgram("test_fs");
    pass->setDepthWrite(true);
    pass->setDepthCheck(true);
    pass->setCullingMode(CULL_NONE);

    Mesh* mesh = MeshManager::getSingleton().createManual("attribsTest");
    SubMesh* basicSM = makeBasicQuad(mesh, -3.0f);
    SubMesh* weightedSM = makeWeightedQuad(mesh, 0.0f);
    SubMesh* fullSM = makeFullQuad(mesh, 3.0f);

    // Sanity-check the mesh-authoring utilities don't choke on blend weights/
    // indices being present alongside the semantics they actually operate on.
    Log::info("generateNormals(weighted)=%s", MeshManager::getSingleton().generateNormals(weightedSM) ? "true" : "false");
    Log::info("generateTangents(weighted)=%s (expected false: no VES_TANGENT)", MeshManager::getSingleton().generateTangents(weightedSM) ? "true" : "false");
    Log::info("generateNormals(full)=%s", MeshManager::getSingleton().generateNormals(fullSM) ? "true" : "false");
    Log::info("generateTangents(full)=%s", MeshManager::getSingleton().generateTangents(fullSM) ? "true" : "false");
    Log::info("transform(full)=%s", MeshManager::getSingleton().transform(fullSM, Mat4()) ? "true" : "false");
    checkGLErrors("mesh authoring utilities");

    Camera camera;
    camera.setPosition(Vec3(0.0f, 0.0f, 6.0f));
    camera.lookAt(Vec3(0.0f, 0.0f, 0.0f));
    CameraMan cameraMan(&camera);

    Clock::time_point last = Clock::now();
    while (window.isOpen())
    {
        Clock::time_point now = Clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;

        window.pollEvents();
        if (window.isMinimized()) continue;

        int width = window.getWidth();
        int height = window.getHeight();
        if (height <= 0) continue;

        cameraMan.update(dt, &window);

        renderSystem.setViewport(0, 0, width, height);
        renderSystem.setProjection(camera.getProjectionMatrix(width / static_cast<float>(height)));
        renderSystem.setView(camera.getViewMatrix());
        renderSystem.clear();

        pass->getFragmentProgramParameters()->setNamedConstant("uColor", 0.2f, 0.4f, 1.0f);
        renderSystem.setModel(Mat4());
        renderSystem.renderSubMesh(basicSM, material);
        checkGLErrors("basicSM draw");

        pass->getFragmentProgramParameters()->setNamedConstant("uColor", 1.0f, 0.3f, 0.2f);
        renderSystem.setModel(Mat4());
        renderSystem.renderSubMesh(weightedSM, material);
        checkGLErrors("weightedSM draw");

        pass->getFragmentProgramParameters()->setNamedConstant("uColor", 0.3f, 1.0f, 0.3f);
        renderSystem.setModel(Mat4());
        renderSystem.renderSubMesh(fullSM, material);
        checkGLErrors("fullSM draw");

        window.swapBuffers();
    }

    MaterialManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    renderSystem.shutdown();
    window.destroy();
    return 0;
}
