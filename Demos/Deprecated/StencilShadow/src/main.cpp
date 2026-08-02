/** ****************************************************************************
  StencilShadowDemo - Ogre-style stencil shadows.
  GPU vertex shader extrusion (sv.vert), z-pass or z-fail (Carmack's Reverse).
  Keys: WASD=camera  O/P=light speed  V=volumes  Z=zpass/zfail  R=shadow tint
        SPACE=pause light  G=record capture.gif
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/OpenGL.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/HardwareBuffer.h"
#include "Aurora/Light.h"
#include "Aurora/Batch.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Platform/Input.h"
#include "Aurora/ShadowVolume.h"
#include "Camera.h"
#include "CameraMan.h"
#include "SDLPlatformWindow.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <vector>

#define MSF_GIF_IMPL
#include "msf_gif.h"

using namespace Aurora;

using Clock = std::chrono::steady_clock;

namespace
{

#pragma pack(push, 1)
struct VertexPN { float x,y,z, nx,ny,nz; };
#pragma pack(pop)

SubMesh* makeBox(Mesh* mesh, const Vec3& mn, const Vec3& mx)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 24;
    sm->indexData->indexCount   = 36;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, 0,               VET_FLOAT3, VES_POSITION);
    decl->addElement(0, sizeof(float)*3, VET_FLOAT3, VES_NORMAL);

    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 24, HBU_STATIC);
    vb->lock();
    VertexPN* v = static_cast<VertexPN*>(vb->getDataPtr());
    float x0=mn.x,x1=mx.x, y0=mn.y,y1=mx.y, z0=mn.z,z1=mx.z;
    struct P { float x,y,z; };
    P pos[24] = {
        {x1,y0,z0},{x1,y1,z0},{x1,y1,z1},{x1,y0,z1},
        {x0,y0,z1},{x0,y1,z1},{x0,y1,z0},{x0,y0,z0},
        {x0,y1,z0},{x0,y1,z1},{x1,y1,z1},{x1,y1,z0},
        {x0,y0,z1},{x0,y0,z0},{x1,y0,z0},{x1,y0,z1},
        {x1,y1,z0},{x1,y0,z0},{x0,y0,z0},{x0,y1,z0},
        {x0,y1,z1},{x0,y0,z1},{x1,y0,z1},{x1,y1,z1},
    };
    float nrm[6][3]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,-1},{0,0,1}};
    for (int f=0;f<6;++f)
        for (int i=0;i<4;++i)
            v[f*4+i]={pos[f*4+i].x,pos[f*4+i].y,pos[f*4+i].z,nrm[f][0],nrm[f][1],nrm[f][2]};
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT, 36, HBU_STATIC);
    ib->lock();
    uint16_t* idx = static_cast<uint16_t*>(ib->getDataPtr());
    for (int f=0;f<6;++f){
        int b=f*4;
        idx[f*6+0]=b; idx[f*6+1]=b+1; idx[f*6+2]=b+2;
        idx[f*6+3]=b; idx[f*6+4]=b+2; idx[f*6+5]=b+3;
    }
    ib->unlock();
    sm->indexData->indexBuffer = ib;
    return sm;
}

SubMesh* makeGround(Mesh* mesh, float hs)
{
    SubMesh* sm = mesh->createSubMesh();
    sm->useSharedVertices = false;
    sm->vertexData->vertexCount = 4;
    sm->indexData->indexCount   = 6;
    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, 0,               VET_FLOAT3, VES_POSITION);
    decl->addElement(0, sizeof(float)*3, VET_FLOAT3, VES_NORMAL);
    HardwareVertexBuffer* vb = new HardwareVertexBuffer(decl->getVertexSize(0), 4, HBU_STATIC);
    vb->lock();
    VertexPN* v = static_cast<VertexPN*>(vb->getDataPtr());
    v[0]={-hs,0,-hs,0,1,0}; v[1]={hs,0,-hs,0,1,0};
    v[2]={hs,0,hs,0,1,0};   v[3]={-hs,0,hs,0,1,0};
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);
    HardwareIndexBuffer* ib = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT, 6, HBU_STATIC);
    ib->lock();
    uint16_t* idx = static_cast<uint16_t*>(ib->getDataPtr());
    idx[0]=0;idx[1]=2;idx[2]=1; idx[3]=0;idx[4]=3;idx[5]=2;
    ib->unlock();
    sm->indexData->indexBuffer = ib;
    return sm;
}

} // namespace

int main(int, char**)
{
    Platform::SDLPlatformWindow window;
    if (!window.create("StencilShadowDemo - WASD:move  O/P:light  V:volumes", 1280, 720, true))
    { Log::error("Failed to create window"); return 1; }

    RenderSystem rs;
    if (!rs.initialize(window.getWidth(), window.getHeight(), true)) return 1;

    FileSystem::getSingleton().addSearchPath("shaders");

    auto ambVs = FileSystem::getSingleton().readText("ambient.vert");
    auto ambFs = FileSystem::getSingleton().readText("ambient.frag");
    auto litVs = FileSystem::getSingleton().readText("lit.vert");
    auto litFs = FileSystem::getSingleton().readText("lit.frag");
    auto svVs  = FileSystem::getSingleton().readText("sv.vert");   // GPU extrusion
    auto svFs  = FileSystem::getSingleton().readText("sv.frag");
    auto occVs = FileSystem::getSingleton().readText("occluder.vert"); // vis only
    auto occFs = FileSystem::getSingleton().readText("occluder.frag");
    if (ambVs.empty()||ambFs.empty()||litVs.empty()||litFs.empty()||svVs.empty()||svFs.empty()||occVs.empty()||occFs.empty())
    { Log::error("StencilShadowDemo: shader load failed"); return 1; }

    GpuProgramManager& gm = GpuProgramManager::getSingleton();
    gm.createProgram("ss_amb_vs",ambVs,GpuProgram::VERTEX_PROGRAM);
    gm.createProgram("ss_amb_fs",ambFs,GpuProgram::FRAGMENT_PROGRAM);
    gm.createProgram("ss_lit_vs",litVs,GpuProgram::VERTEX_PROGRAM);
    gm.createProgram("ss_lit_fs",litFs,GpuProgram::FRAGMENT_PROGRAM);
    gm.createProgram("ss_sv_vs", svVs, GpuProgram::VERTEX_PROGRAM);
    gm.createProgram("ss_sv_fs", svFs, GpuProgram::FRAGMENT_PROGRAM);
    gm.createProgram("ss_occ_vs",occVs,GpuProgram::VERTEX_PROGRAM);
    gm.createProgram("ss_occ_fs",occFs,GpuProgram::FRAGMENT_PROGRAM);

    // --- Ambient pass material ---
    Material* ambMat = MaterialManager::getSingleton().create("SS_Ambient");
    Pass* ambPass = ambMat->createTechnique()->createPass();
    ambPass->setVertexProgram("ss_amb_vs"); ambPass->setFragmentProgram("ss_amb_fs");
    ambPass->setDepthWrite(true); ambPass->setDepthCheck(true);
    ambPass->setCullingMode(CULL_CLOCKWISE);

    // --- Shadow volume material: GPU extrusion via sv.vert, CULL_NONE, colour off externally ---
    Material* shadowMat = MaterialManager::getSingleton().create("SS_Shadow");
    Pass* shadowPass = shadowMat->createTechnique()->createPass();
    shadowPass->setVertexProgram("ss_sv_vs"); shadowPass->setFragmentProgram("ss_sv_fs");
    shadowPass->setDepthWrite(false); shadowPass->setDepthCheck(true);
    // z-fail counts volume faces BEHIND the visible fragment. On the caster's
    // own lit surface the dark cap (at infinity) is behind it and increments,
    // so the light cap - the caster's lit triangles, exactly coplanar with
    // that surface - must decrement to cancel it, i.e. it has to reliably
    // *fail* the depth test. Coplanar means the comparison is a tie decided
    // by float rounding between two different shader programs; when the cap
    // happened to pass instead, the +1 stood alone and the whole caster came
    // out flagged as inside its own shadow, drawing ambient-only as a solid
    // black box. Biasing the volume away from the camera makes the light cap
    // land strictly behind the surface, so it fails - and cancels - every time.
    shadowPass->setDepthFunc(CMPF_LESS);
    shadowPass->setDepthBias(1.0f, 1.0f);
    shadowPass->setCullingMode(CULL_NONE);

    // --- Volume visualisation (additive red, no depth test) ---
    Material* visMat = MaterialManager::getSingleton().create("SS_ShadowVis");
    Pass* visPass = visMat->createTechnique()->createPass();
    visPass->setVertexProgram("ss_occ_vs"); visPass->setFragmentProgram("ss_occ_fs");
    visPass->setDepthWrite(false); visPass->setDepthCheck(false);
    visPass->setCullingMode(CULL_NONE);
    visPass->setSceneBlending(SBF_ONE, SBF_ONE);
    visPass->getFragmentProgramParameters()->setNamedConstant("uColor",0.5f,0.0f,0.0f);

    // --- Shadow-area tint (additive red over the actual scene silhouette,
    // wherever stencil != 0): makes it obvious which pixels the stencil test
    // considers "in shadow", as opposed to a surface just facing away from
    // the light (ambient-only self-shading looks identical to shadow otherwise).
    Material* shadowTintMat = MaterialManager::getSingleton().create("SS_ShadowTint");
    Pass* shadowTintPass = shadowTintMat->createTechnique()->createPass();
    shadowTintPass->setVertexProgram("ss_occ_vs"); shadowTintPass->setFragmentProgram("ss_occ_fs");
    shadowTintPass->setDepthWrite(false); shadowTintPass->setDepthCheck(false);
    shadowTintPass->setCullingMode(CULL_CLOCKWISE);
    shadowTintPass->setSceneBlending(SBF_ONE, SBF_ONE);
    shadowTintPass->getFragmentProgramParameters()->setNamedConstant("uColor",0.8f,0.0f,0.0f);

    // --- Lit additive pass (additive blend, stencil==0 set externally) ---
    Material* litMat = MaterialManager::getSingleton().create("SS_Lit");
    Pass* litPass = litMat->createTechnique()->createPass();
    litPass->setVertexProgram("ss_lit_vs"); litPass->setFragmentProgram("ss_lit_fs");
    litPass->setDepthWrite(false);
    // This pass redraws the same triangles as the ambient pass, at the same
    // depth, so ties must reliably pass (CMPF_LESS_EQUAL) - and it still has to be
    // properly occluded by OTHER objects at genuinely different depths, so
    // depth check can't just be switched off (that made every object draw
    // additively on top of whatever else was behind it, looking transparent
    // wherever two casters overlapped on screen). CMPF_LESS_EQUAL alone isn't
    // quite enough either: the ambient and lit passes are two separately
    // compiled shader programs, and there's no guarantee they interpolate
    // depth to the exact same bits for "the same" expression - so this also
    // biases the lit pass a hair closer to the camera (glPolygonOffset) to
    // win same-surface ties outright rather than depend on an exact tie.
    litPass->setDepthCheck(true);
    litPass->setDepthFunc(CMPF_LESS_EQUAL);
    litPass->setDepthBias(-1.0f, -1.0f);
    litPass->setCullingMode(CULL_CLOCKWISE);
    litPass->setSceneBlending(SBF_ONE, SBF_ONE);
    litPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightCount",       ACT_LIGHT_COUNT);
    litPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightPosition[0]", ACT_LIGHT_POSITION,0);
    litPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightDiffuse[0]",  ACT_LIGHT_DIFFUSE_COLOUR,0);
    litPass->getFragmentProgramParameters()->setNamedAutoConstant("uLightAttenuation[0]",ACT_LIGHT_ATTENUATION,0);

    // --- Scene geometry ---
    Mesh* sceneMesh = MeshManager::getSingleton().createManual("ssScene");
    SubMesh* groundSM = makeGround(sceneMesh, 30.0f);
    SubMesh* box1SM   = makeBox(sceneMesh, Vec3(-3,0,-3), Vec3(-1,6,-1));
    SubMesh* box2SM   = makeBox(sceneMesh, Vec3( 1,0, 0), Vec3( 3,4, 2));
    SubMesh* box3SM   = makeBox(sceneMesh, Vec3(-2,0, 4), Vec3( 0,5, 6));

    // --- Shadow edge lists (built once per shadow caster) ---
    ShadowEdgeList el1, el2, el3;
    el1.build(box1SM); el2.build(box2SM); el3.build(box3SM);

    // --- Dynamic shadow volume SubMesh: VET_FLOAT4 (xyz pos, w=keep/extrude) ---
    const int kMaxShadowVerts = 65536;
    Mesh* shadowMesh = MeshManager::getSingleton().createManual("ssShadowVol");
    SubMesh* shadowSM = shadowMesh->createSubMesh();
    shadowSM->useSharedVertices = false;
    shadowSM->vertexData->vertexCount = 0;
    shadowSM->vertexData->vertexDeclaration->addElement(0, 0, VET_FLOAT4, VES_POSITION);
    HardwareVertexBuffer* svVB = new HardwareVertexBuffer(sizeof(float)*4, kMaxShadowVerts, HBU_DYNAMIC);
    shadowSM->vertexData->vertexBufferBinding->setBinding(0, svVB);

    // Temp buffer reused each frame
    std::vector<Vec4> shadowVerts4;

    // --- Light ---
    Light light(LT_POINT);
    light.setDiffuseColour(1.0f, 0.95f, 0.85f);
    light.setAttenuation(500.0f, 1.0f, 0.02f, 0.0f);
    rs.addLight(&light);

    // --- Camera ---
    Camera camera;
    camera.setPosition(Vec3(0.0f, 10.0f, 18.0f));
    camera.lookAt(Vec3(0.0f, 2.0f, 0.0f));
    camera.setFOV(55.0f); camera.setNearClip(0.5f); camera.setFarClip(500.0f);
    CameraMan cameraMan(&camera);
    cameraMan.setMoveSpeed(8.0f);

    BatchRenderer batch;
    if (!batch.Init()) return 1;
    batch.Resize(window.getWidth(), window.getHeight());

    bool visualise = false;
    bool useZFail = false; // z-pass by default; Z toggles (see ShadowVolume.h)
    bool shadowTint = false;
    bool lightPaused = false;
    float lightSpeed = 0.8f;
    float time = 0.0f;
    Clock::time_point last = Clock::now();


 
    
    // --- G: record a .gif of what's actually on screen (frames grabbed via
    // glReadPixels), so behaviour that only shows up while playing - not in a
    // single screenshot - can be inspected afterwards. Auto-stops after
    // kGifMaxFrames so it can't be left running by accident.
    bool gifRecording = false;
    MsfGifState gifState = {};
    std::vector<uint8_t> gifPixels;
    float gifAccum = 0.0f;
    int gifFrameCount = 0;
    const float kGifFrameInterval = 1.0f / 12.0f; // capture at ~12fps
    const int   kGifMaxFrames = 150;               // ~12.5s at 12fps

    Log::info("StencilShadowDemo: GPU-extruded stencil shadows  WASD=cam  O/P=light  V=volumes  Z=zpass/zfail  R=tint shadow area red  SPACE=pause light  G=record capture.gif");

    while (window.isOpen())
    {
        Clock::time_point now = Clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        if (!lightPaused) time += dt;

        window.pollEvents();
        if (window.isMinimized()) continue;

        cameraMan.update(dt, &window);
        if (Input::IsKeyPressed(KEY_V)) visualise = !visualise;
        if (Input::IsKeyPressed(KEY_R)) shadowTint = !shadowTint;
        if (Input::IsKeyPressed(KEY_Z)) useZFail = !useZFail;
        if (Input::IsKeyPressed(KEY_SPACE)) lightPaused = !lightPaused;
        if (Input::IsKeyDown(KEY_O)) lightSpeed = std::max(lightSpeed-dt*0.5f, 0.0f);
        if (Input::IsKeyDown(KEY_P)) lightSpeed = std::min(lightSpeed+dt*0.5f, 5.0f);

        int width = window.getWidth(), height = window.getHeight();
        if (height <= 0) continue;

        if (Input::IsKeyPressed(KEY_G))
        {
            if (!gifRecording)
            {
                gifPixels.resize((size_t)width * height * 4);
                msf_gif_begin(&gifState, width, height);
                gifAccum = 0.0f;
                gifFrameCount = 0;
                gifRecording = true;
                Log::info("StencilShadowDemo: GIF recording started (G to stop)");
            }
            else
            {
                MsfGifResult result = msf_gif_end(&gifState);
                if (result.data)
                {
                    FILE* fp = fopen("capture.gif", "wb");
                    if (fp) { fwrite(result.data, result.dataSize, 1, fp); fclose(fp);
                        Log::info("StencilShadowDemo: wrote capture.gif (%d frames)", gifFrameCount); }
                }
                msf_gif_free(result);
                gifRecording = false;
            }
        }

        Vec3 lightPos(cosf(time*lightSpeed)*9.0f, 7.0f+sinf(time*0.4f)*2.0f, sinf(time*lightSpeed)*9.0f);
        light.setPosition(lightPos);

        // One projection matrix for the whole frame (ambient/shadow/lit/vis all
        // use it - Ogre does the same whenever stencil shadows are enabled, see
        // SceneManager::_renderScene's "infinite far distance" override).
        //  - z-fail compares the shadow volume's un-extruded (w=1) verts against
        //    the depth buffer written by the ambient pass; a different
        //    projection there would desync the two depths right at the caster
        //    surface, and the shadow looks detached from the object casting it.
        //  - the GPU extrudes silhouette verts to infinity (w=0 in sv.vert),
        //    which needs an infinite-far projection or it gets far-plane clipped.
        Mat4 sceneProj = Mat4::PerspectiveInfinite(camera.getFOV(), width/(float)height, camera.getNearClip());

        rs.setProjection(sceneProj);
        rs.setView(camera.getViewMatrix());
        rs.setRenderTarget(nullptr);
        rs.setViewport(0, 0, width, height);
        rs.setClearColor(0,0,0,1);
        rs.clear(true, true, true); // colour + depth + stencil

        Vec3 gAlbedo(0.55f,0.50f,0.40f), bAlbedo(0.70f,0.60f,0.50f);

        auto drawScene = [&](Material* mat, Pass* pass) {
            pass->getFragmentProgramParameters()->setNamedConstant("uAlbedo",gAlbedo.x,gAlbedo.y,gAlbedo.z);
            rs.setModel(Mat4()); rs.renderSubMesh(groundSM, mat);
            pass->getFragmentProgramParameters()->setNamedConstant("uAlbedo",bAlbedo.x,bAlbedo.y,bAlbedo.z);
            rs.setModel(Mat4()); rs.renderSubMesh(box1SM, mat);
            rs.setModel(Mat4()); rs.renderSubMesh(box2SM, mat);
            rs.setModel(Mat4()); rs.renderSubMesh(box3SM, mat);
        };

        // Upload GPU-extrusion Vec4 shadow volume (side walls + light cap + dark cap)
        auto renderVol = [&](ShadowEdgeList& el, Material* mat) {
            int count = el.buildVolumeGPU(lightPos, shadowVerts4, useZFail, 0.0025f);
            if (count <= 0 || count > kMaxShadowVerts) return;
            svVB->lock();
            memcpy(svVB->getDataPtr(), shadowVerts4.data(), count * sizeof(Vec4));
            svVB->unlock();
            shadowSM->vertexData->vertexCount = count;
            // Pass light position to the GPU extrusion vertex shader
            mat->getTechnique()->getPasses()[0]->getVertexProgramParameters()->setNamedConstant("uLightPos", lightPos.x, lightPos.y, lightPos.z);
            rs.setModel(Mat4());
            rs.renderSubMesh(shadowSM, mat);
        };

        // Pass 1: Ambient (writes depth, small ambient colour)
        rs.setStencilTest(false);
        rs.setColorWriteEnabled(true);
     
        drawScene(ambMat, ambPass);

        // Pass 2: Shadow volumes → stencil z-fail / Carmack's Reverse (colour off, depth write off)
        // Front-face z-fail → DECREMENT  (shadow volume face between scene and camera)
        // Back-face  z-fail → INCREMENT
        rs.setColorWriteEnabled(false);
        rs.setDepthWrite(false);
        rs.setStencilTest(true);
        rs.setStencilFunc(CMPF_ALWAYS_PASS, 0, 0xFF);
        if (useZFail)
        {
            // Carmack's reverse: count volume faces that FAIL the depth test.
            rs.setStencilOp(SF_FRONT, SOP_KEEP, SOP_DECREMENT_WRAP, SOP_KEEP);
            rs.setStencilOp(SF_BACK,  SOP_KEEP, SOP_INCREMENT_WRAP, SOP_KEEP);
        }
        else
        {
            // z-pass: count volume faces that PASS, i.e. lie in front of the
            // fragment. Front faces increment, back faces decrement - the
            // mirror image of z-fail 
   
            rs.setStencilOp(SF_FRONT, SOP_KEEP, SOP_KEEP, SOP_INCREMENT_WRAP);
            rs.setStencilOp(SF_BACK,  SOP_KEEP, SOP_KEEP, SOP_DECREMENT_WRAP);
        }
 
        renderVol(el1, shadowMat);
        renderVol(el2, shadowMat);
        renderVol(el3, shadowMat);

        // Pass 3: Lit additive (stencil == 0 = outside shadow)
        rs.setColorWriteEnabled(true);
        rs.setStencilOp(SF_FRONT_AND_BACK, SOP_KEEP, SOP_KEEP, SOP_KEEP);
        rs.setStencilFunc(CMPF_EQUAL, 0, 0xFF);
        drawScene(litMat, litPass);

        // Optional: tint whatever the stencil test actually considers "in
        // shadow" (stencil != 0) bright red. Ground only - the casters'
        // own unlit faces are also legitimately "in shadow" (a box shades
        // its own far side), and tinting those too makes the whole box look
        // solid red, which reads as "extra geometry" rather than "this
        // surface is shadowed". Ground-only keeps the picture unambiguous.
        if (shadowTint)
        {
            rs.setStencilFunc(CMPF_NOT_EQUAL, 0, 0xFF);
            shadowTintPass->getFragmentProgramParameters()->setNamedConstant("uColor",0.8f,0.0f,0.0f);
            rs.setModel(Mat4()); rs.renderSubMesh(groundSM, shadowTintMat);
        }

        // Restore
        rs.setStencilTest(false);
        rs.setDepthWrite(true);

        // Optional: shadow volume visualisation
        if (visualise)
        {
            renderVol(el1, visMat);
            renderVol(el2, visMat);
            renderVol(el3, visMat);
        }

        // HUD
        static float fpsAcc=0; static int fpsN=0; static float fps=0;
        fpsAcc+=dt; fpsN++;
        if (fpsAcc>=0.5f){fps=fpsN/fpsAcc;fpsAcc=0;fpsN=0;}

        Mat4 ortho=Mat4::Ortho(0,(float)width,(float)height,0,-1,1);
        batch.SetProjection(ortho); batch.SetDepthTest(false); batch.SetDepthWrite(false);
        batch.SetBlend(true); batch.SetCullFace(false);
        batch.BeginFrame();
        batch.SetColor((unsigned char)255,(unsigned char)255,(unsigned char)255,(unsigned char)255);
        char buf[256];
        snprintf(buf,sizeof(buf),"FPS:%.1f  [Z]%s  [V]volumes:%s  [R]shadowTint:%s  [O/P]light:%.1f  [SPACE]paused:%s",
            fps,useZFail?"z-fail(caps)":"z-pass",visualise?"ON":"OFF",shadowTint?"ON":"OFF",lightSpeed,lightPaused?"ON":"OFF");
        batch.DrawText(10.f,10.f,14.f,buf);
        batch.EndFrame(); batch.DrawRenderBatch();
        batch.SetBlend(false); batch.SetDepthTest(true); batch.SetDepthWrite(true);

        if (gifRecording)
        {
            gifAccum += dt;
            if (gifAccum >= kGifFrameInterval)
            {
                int centiSeconds = std::max(1, (int)(gifAccum * 100.0f));
                gifAccum = 0.0f;
                glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, gifPixels.data());
                // glReadPixels is bottom-up; negative pitch flips it top-down for the gif.
                // msf_gif_frame() itself offsets the pointer to the last row when pitch < 0
                // (see msf_gif.h:595) - passing an already-offset pointer here double-applies
                // that and reads past the buffer.
                msf_gif_frame(&gifState, gifPixels.data(), centiSeconds, 16, -width * 4);
                if (++gifFrameCount >= kGifMaxFrames)
                {
                    MsfGifResult result = msf_gif_end(&gifState);
                    if (result.data)
                    {
                        FILE* fp = fopen("capture.gif", "wb");
                        if (fp) { fwrite(result.data, result.dataSize, 1, fp); fclose(fp);
                            Log::info("StencilShadowDemo: wrote capture.gif (%d frames, auto-stopped)", gifFrameCount); }
                    }
                    msf_gif_free(result);
                    gifRecording = false;
                }
            }
        }

        window.swapBuffers();
    }

    if (gifRecording)
    {
        MsfGifResult result = msf_gif_end(&gifState);
        if (result.data)
        {
            FILE* fp = fopen("capture.gif", "wb");
            if (fp) { fwrite(result.data, result.dataSize, 1, fp); fclose(fp); }
        }
        msf_gif_free(result);
    }

    batch.Shutdown();
    rs.removeLight(&light);
    MaterialManager::getSingleton().removeAll();
    MeshManager::getSingleton().removeAll();
    GpuProgramManager::getSingleton().removeAll();
    rs.shutdown();
    window.destroy();
    return 0;
}
