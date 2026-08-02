/** ****************************************************************************
  CSMFitDebug - Fase 2 test for the CSM plan (see
  /home/djoker/.claude/plans/glowing-sprouting-umbrella.md): validates
  PSSMSplitCalculator's split formula against a printed reference and lets
  you fly around a static scene watching FocusedShadowCameraSetup fit an
  ortho box per cascade, drawn as wireframe (frustum sub-region in the
  cascade's colour, fitted shadow ortho box in white) - the way to catch
  gaps/overlaps or a fit that doesn't track the caster bounds visually,
  before any actual shadow-map texture exists.

  Keys: WASD+RMB fly, L toggles light rotation.
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/Batch.h"
#include "Aurora/GLStateCacheManager.h"
#include "Aurora/Shadow/PSSMSplitCalculator.h"
#include "Aurora/Shadow/FocusedShadowCameraSetup.h"
#include "Aurora/Platform/Input.h"
#include "Camera.h"
#include "CameraMan.h"
#include "SDLPlatformWindow.h"

#include <chrono>
#include <cstdio>
#include <cmath>
#include <vector>

using namespace Aurora;
using Clock = std::chrono::steady_clock;

namespace
{

// 4 cascade colours, matching the convention Fase 6's debug_csm_cascades.frag
// will reuse later (red/green/blue/yellow near to far).
const unsigned char kCascadeColours[4][3] = {
    {230, 70, 70}, {90, 220, 90}, {90, 150, 230}, {230, 210, 70}
};

void drawWireBoxFromCorners(BatchRenderer& batch, const Vec3 c[8])
{
    // c[0..3] = one face CCW, c[4..7] = opposite face CCW, c[i+4] "paired"
    // with c[i] - matches both Frustum::build's near/far pairing and this
    // file's own light-space-box corner order.
    static const int edges[12][2] = {
        {0,1},{1,2},{2,3},{3,0}, // face A
        {4,5},{5,6},{6,7},{7,4}, // face B
        {0,4},{1,5},{2,6},{3,7}  // connecting edges
    };
    for (auto& e : edges)
        batch.DrawLine3D(c[e[0]].x, c[e[0]].y, c[e[0]].z, c[e[1]].x, c[e[1]].y, c[e[1]].z);
}

// Extracts the 8 world-space corners of an ortho box from its combined
// view-proj matrix by unprojecting the NDC unit cube - works for any ortho
// projection regardless of orientation, so it doubles as a visual check that
// CascadeFitResult's matrices are internally consistent.
void worldCornersFromViewProj(const Mat4& viewProj, Vec3 outCorners[8])
{
    Mat4 inv = Mat4::Inverse(viewProj);
    static const float ndc[8][3] = {
        {-1,-1,-1}, {1,-1,-1}, {1,1,-1}, {-1,1,-1},
        {-1,-1, 1}, {1,-1, 1}, {1,1, 1}, {-1,1, 1}
    };
    for (int i = 0; i < 8; ++i)
    {
        Vec4 p = inv * Vec4(ndc[i][0], ndc[i][1], ndc[i][2], 1.0f);
        outCorners[i] = Vec3(p.x / p.w, p.y / p.w, p.z / p.w);
    }
}

} // namespace

int main(int, char**)
{
    // ---- Fase 2 console check: PSSM split formula vs. a hand-computed
    // reference for near=0.1, far=200, lambda=0.95, N=4 ----
    {
        std::vector<float> splits;
        PSSMSplitCalculator::computeSplitPoints(4, 0.1f, 200.0f, 0.95f, splits);
        Log::info("PSSM splits (near=0.1 far=200 lambda=0.95 N=4):");
        for (size_t i = 0; i < splits.size(); ++i)
        {
            // Reference: split_i = lambda*near*(far/near)^(i/N) + (1-lambda)*(near+i/N*(far-near))
            float fraction = static_cast<float>(i) / 4.0f;
            float logS = 0.1f * std::pow(200.0f / 0.1f, fraction);
            float uniS = 0.1f + fraction * (200.0f - 0.1f);
            float ref = 0.95f * logS + 0.05f * uniS;
            if (i == 0) ref = 0.1f;
            if (i == splits.size() - 1) ref = 200.0f;
            Log::info("  split[%zu] = %.4f (reference %.4f, delta %.6f)", i, splits[i], ref, splits[i] - ref);
        }
    }

    Platform::SDLPlatformWindow window;
    if (!window.create("CSMFitDebug - WASD+RMB fly, L: rotate light", 1280, 720, false))
    {
        Log::error("Failed to create window");
        return 1;
    }

    GLStateCacheManager& cache = GLStateCacheManager::getSingleton();
    cache.initializeCache();

    BatchRenderer batch;
    if (!batch.Init())
    {
        Log::error("BatchRenderer::Init failed");
        return 1;
    }
    batch.Resize(window.getWidth(), window.getHeight());

    Camera camera;
    camera.setPosition(Vec3(0.f, 15.f, 40.f));
    camera.setYawPitch(0.f, -15.f);
    camera.setFOV(60.f);
    camera.setNearClip(0.1f);
    camera.setFarClip(200.0f);
    CameraMan cameraMan(&camera);
    cameraMan.setMoveSpeed(25.f);

    // Static "scene" caster bounds - a ground slab plus a tall block, wide
    // enough that the fitted ortho boxes visibly differ per cascade instead
    // of all degenerating to the same window.
    BoundingBox casterBounds(Vec3(-40.f, 0.f, -40.f), Vec3(40.f, 15.f, 40.f));

    const int kNumCascades = 4;
    const int kShadowMapRes = 1024;
    bool rotateLight = true;
    float lightAngle = 45.0f;

    Clock::time_point last = Clock::now();

    while (window.isOpen())
    {
        Clock::time_point now = Clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;

        window.pollEvents();
        if (window.isMinimized()) continue;

        cameraMan.update(dt, &window);
        if (Input::IsKeyPressed(KEY_L)) rotateLight = !rotateLight;
        if (rotateLight) lightAngle += 10.0f * dt;

        Vec3 lightDir = Vec3(std::cos(degToRad(lightAngle)) * 0.5f, -1.0f,
                              std::sin(degToRad(lightAngle)) * 0.5f).normalized();

        cache.setDepthMask(true);
        glClearColor(0.08f, 0.08f, 0.11f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        int W = window.getWidth(), H = window.getHeight();
        if (H <= 0) continue;

        Mat4 proj = camera.getProjectionMatrix((float)W / (float)H);
        Mat4 view = camera.getViewMatrix();

        // ---- Full-range frustum corners (camera's own near/far), used to
        // interpolate each cascade's sub-frustum along the straight lateral
        // edges (valid for a perspective frustum - see FocusedShadowCameraSetup.h). ----
        Frustum fullFrustum;
        fullFrustum.build(view, proj);
        Vec3 fullCorners[8];
        for (int i = 0; i < 8; ++i) fullCorners[i] = fullFrustum.getCorner(i);

        std::vector<float> splits;
        PSSMSplitCalculator::computeSplitPoints(kNumCascades, camera.getNearClip(), camera.getFarClip(), 0.95f, splits);

        batch.SetProjection(proj * view);
        batch.SetDefault3DState();
        batch.SetColor((unsigned char)55, (unsigned char)55, (unsigned char)65, (unsigned char)255);
        batch.DrawWireGrid(0.f, 40, 4.0f);
        batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
        batch.DrawWireBox(casterBounds.min.x, casterBounds.min.y, casterBounds.min.z,
                           casterBounds.max.x, casterBounds.max.y, casterBounds.max.z);

        for (int cascade = 0; cascade < kNumCascades; ++cascade)
        {
            float t0 = (splits[cascade] - camera.getNearClip()) / (camera.getFarClip() - camera.getNearClip());
            float t1 = (splits[cascade + 1] - camera.getNearClip()) / (camera.getFarClip() - camera.getNearClip());

            Vec3 subCorners[8];
            for (int i = 0; i < 4; ++i)
            {
                subCorners[i]     = fullCorners[i] + (fullCorners[i + 4] - fullCorners[i]) * t0;
                subCorners[i + 4] = fullCorners[i] + (fullCorners[i + 4] - fullCorners[i]) * t1;
            }

            CascadeFitResult fit = FocusedShadowCameraSetup::fit(
                lightDir, subCorners, casterBounds, kShadowMapRes, camera.getFarClip());

            Vec3 orthoCorners[8];
            worldCornersFromViewProj(fit.viewProjMatrix, orthoCorners);

            const unsigned char* col = kCascadeColours[cascade];
            batch.SetColor(col[0], col[1], col[2], (unsigned char)255);
            drawWireBoxFromCorners(batch, subCorners);

            batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)180);
            drawWireBoxFromCorners(batch, orthoCorners);
        }

        // Flush the 3D pass's pending vertices with the 3D projection still
        // active - BatchRenderer only auto-flushes in EndFrame(), and
        // SetProjection() below doesn't flush first, so skipping this would
        // draw the buffered 3D geometry through the 2D ortho matrix instead.
        batch.DrawRenderBatch();

        Mat4 ortho2D = Mat4::Ortho(0.f, (float)W, (float)H, 0.f, -1.f, 1.f);
        batch.SetProjection(ortho2D);
        batch.SetDepthTest(false);
        batch.SetDepthWrite(false);
        batch.SetBlend(true);
        batch.SetCullFace(false);
        batch.BeginFrame();
        batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
        batch.DrawText(10.f, 10.f, 16.f, "CSMFitDebug - coloured = cascade sub-frustum, white = fitted shadow ortho box");
        char line[128];
        snprintf(line, sizeof(line), "Light angle: %.0f deg (L: %s rotation)", lightAngle, rotateLight ? "stop" : "start");
        batch.DrawText(10.f, 30.f, 16.f, line);
        batch.EndFrame();
        batch.DrawRenderBatch();

        window.swapBuffers();
    }

    batch.Shutdown();
    window.destroy();
    return 0;
}
