/** ****************************************************************************
  BatchTest - exercises the BatchRenderer:
    * 3D scene: grid, axes, wireframe + solid shapes (box, sphere, cylinder, capsule)
    * 2D HUD: FPS counter, shape labels
    * WASD + RMB look camera
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/Batch.h"
#include "Aurora/GLStateCacheManager.h"
#include "Aurora/Platform/Input.h"
#include "Camera.h"
#include "CameraMan.h"
#include "SDLPlatformWindow.h"

#include <chrono>
#include <cstdio>

using Clock = std::chrono::steady_clock;

int main(int, char**)
{
    // -----------------------------------------------------------------------
    // Window + GL context
    // -----------------------------------------------------------------------
    Aurora::Platform::SDLPlatformWindow window;
    if (!window.create("BatchTest", 1280, 720, false))
    {
        Aurora::Log::error("Failed to create window");
        return 1;
    }

    Aurora::GLStateCacheManager& cache = Aurora::GLStateCacheManager::getSingleton();
    cache.initializeCache();

    // -----------------------------------------------------------------------
    // Batch renderer
    // -----------------------------------------------------------------------
    Aurora::BatchRenderer batch;
    Aurora::BatchRenderer::Config cfg;
    cfg.maxVertices  = 65535;
    cfg.maxDrawCalls = 512;
    if (!batch.Init(cfg))
    {
        Aurora::Log::error("BatchRenderer::Init failed");
        return 1;
    }
    batch.Resize(window.getWidth(), window.getHeight());

    // Small checkerboard texture, just to have something with real UVs to
    // test DrawTexture against the soft-clip rect (rotated, so the UV
    // interpolation added to EmitTexturedTriangle gets exercised).
    GLuint checkerTex = 0;
    {
        const int TS = 16;
        unsigned char pixels[TS * TS * 4];
        for (int py = 0; py < TS; ++py)
        {
            for (int px = 0; px < TS; ++px)
            {
                bool on = ((px / 2) + (py / 2)) % 2 == 0;
                int idx = (py * TS + px) * 4;
                pixels[idx + 0] = on ? 255 : 40;
                pixels[idx + 1] = on ? 200 : 40;
                pixels[idx + 2] = 60;
                pixels[idx + 3] = 255;
            }
        }
        glGenTextures(1, &checkerTex);
        glBindTexture(GL_TEXTURE_2D, checkerTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TS, TS, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }

    // -----------------------------------------------------------------------
    // Camera
    // -----------------------------------------------------------------------
    Aurora::Camera camera;
    camera.setPosition(Vec3(0.f, 3.f, 8.f));
    camera.setYawPitch(0.f, -15.f);
    Aurora::CameraMan cameraMan(&camera);
    cameraMan.setMoveSpeed(8.f);

    // -----------------------------------------------------------------------
    // Main loop
    // -----------------------------------------------------------------------
    Clock::time_point last = Clock::now();
    float fpsTime = 0.f;
    int   fpsFrames = 0;
    float fps = 0.f;

    // Rotation angle for the shapes
    float angle = 0.f;

    // Press T to toggle a 2D shapes test screen (checks DrawLine/Rect/Circle/
    // Ellipse/Arc/Ring/Polygon/Polyline/Triangle/ThickLine all render).
    bool show2DTest = false;

    // Press C to toggle the soft-clip test screen: a rect follows the mouse
    // and clips the shapes drawn underneath it (fill, outline, lines, and a
    // rotated rect to check clipping still works against a rotated quad).
    bool showClipTest = false;

    while (window.isOpen())
    {
        Clock::time_point now = Clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;

        window.pollEvents();
        if (window.isMinimized()) continue;

        cameraMan.update(dt, &window);
        angle += 30.f * dt; // degrees/sec
        if (angle > 360.f) angle -= 360.f;

        if (Input::IsKeyPressed(KEY_T)) { show2DTest = !show2DTest; showClipTest = false; }
        if (Input::IsKeyPressed(KEY_C)) { showClipTest = !showClipTest; show2DTest = false; }

        // FPS counter
        fpsTime += dt;
        fpsFrames++;
        if (fpsTime >= 0.5f)
        {
            fps = fpsFrames / fpsTime;
            fpsTime = 0.f;
            fpsFrames = 0;
        }

        // Clear
        // NOTE: glClear(GL_DEPTH_BUFFER_BIT) is a no-op if glDepthMask is
        // GL_FALSE, which is exactly the state the previous frame's 2D HUD
        // pass leaves it in. Force depth writes on before clearing so the
        // depth buffer is actually reset every frame.
        cache.setDepthMask(true);
        glClearColor(0.12f, 0.12f, 0.15f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        const int W = window.getWidth(), H = window.getHeight();

        if (show2DTest)
        {
            // ------------------------------------------------------------
            // 2D shapes test screen — depth test OFF, ortho projection
            // ------------------------------------------------------------
            Mat4 ortho2D = Mat4::Ortho(0.f, (float)W, (float)H, 0.f, -1.f, 1.f);
            batch.SetProjection(ortho2D);
            batch.SetDepthTest(false);
            batch.SetDepthWrite(false);
            batch.SetBlend(true);
            batch.SetCullFace(false);

            batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
            batch.DrawText(10.f, 10.f, 16.f, "2D SHAPES TEST (press T to go back)");

            // Line + thick line
            batch.SetColor((unsigned char)255, (unsigned char)80, (unsigned char)80, (unsigned char)255);
            batch.DrawLine(40.f, 60.f, 180.f, 60.f);
            batch.DrawThickLine(40.f, 80.f, 180.f, 80.f, 6.f);

            // Triangle
            batch.SetColor((unsigned char)80, (unsigned char)255, (unsigned char)80, (unsigned char)255);
            batch.DrawTriangle(220.f, 120.f, 260.f, 60.f, 300.f, 120.f);

            // Rect (filled + outline)
            batch.SetColor((unsigned char)80, (unsigned char)160, (unsigned char)255, (unsigned char)255);
            batch.DrawRect(340.f, 60.f, 80.f, 60.f, true);
            batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
            batch.DrawRect(440.f, 60.f, 80.f, 60.f, false);

            // Quad
            batch.SetColor((unsigned char)255, (unsigned char)200, (unsigned char)80, (unsigned char)255);
            batch.DrawQuad(540.f, 60.f, 80.f, 60.f);

            // Circle
            batch.SetColor((unsigned char)200, (unsigned char)100, (unsigned char)255, (unsigned char)255);
            batch.DrawCircle(690.f, 90.f, 40.f, 32);

            // Ellipse (filled + outline)
            batch.SetColor((unsigned char)100, (unsigned char)255, (unsigned char)220, (unsigned char)255);
            batch.DrawEllipse(800.f, 90.f, 50.f, 30.f, true, 32);
            batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
            batch.DrawEllipse(910.f, 90.f, 50.f, 30.f, false, 32);

            // Arc
            batch.SetColor((unsigned char)255, (unsigned char)140, (unsigned char)140, (unsigned char)255);
            batch.DrawArc(1010.f, 90.f, 40.f, 0.f, 270.f, 32);

            // Ring (filled + outline)
            batch.SetColor((unsigned char)140, (unsigned char)200, (unsigned char)255, (unsigned char)255);
            batch.DrawRing(1120.f, 90.f, 20.f, 40.f, true, 32);

            // Polygon
            batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)120, (unsigned char)255);
            batch.DrawPolygon(690.f, 220.f, 6, 45.f, 0.f, true);
            batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
            batch.DrawPolygon(800.f, 220.f, 5, 45.f, -90.f, false);

            // Polyline
            batch.SetColor((unsigned char)120, (unsigned char)255, (unsigned char)180, (unsigned char)255);
            float pts[] = { 900.f, 260.f, 940.f, 180.f, 980.f, 240.f, 1020.f, 190.f, 1060.f, 250.f };
            batch.DrawPolyline(pts, 5);

            batch.DrawRenderBatch();
            window.swapBuffers();
            continue;
        }

        if (showClipTest)
        {
            // ------------------------------------------------------------
            // Soft-clip test screen — clip rect follows the mouse.
            // ------------------------------------------------------------
            Mat4 ortho2D = Mat4::Ortho(0.f, (float)W, (float)H, 0.f, -1.f, 1.f);
            batch.SetProjection(ortho2D);
            batch.SetDepthTest(false);
            batch.SetDepthWrite(false);
            batch.SetBlend(true);
            batch.SetCullFace(false);

            batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
            batch.DrawText(10.f, 10.f, 16.f, "SOFT CLIP TEST (press C to go back)");
            batch.DrawText(10.f, 30.f, 12.f, "Clip rect follows the mouse - fill/outline/line/rotated rect");

            float mx = (float)Input::GetMouseX();
            float my = (float)Input::GetMouseY();
            float clipW = 260.f, clipH = 180.f;
            float clipX = mx - clipW * 0.5f;
            float clipY = my - clipH * 0.5f;

            batch.SetClipRect(clipX, clipY, clipW, clipH);

            // Filled rect
            batch.SetColor((unsigned char)80, (unsigned char)160, (unsigned char)255, (unsigned char)255);
            batch.DrawRect(200.f, 150.f, 140.f, 100.f, true);

            // Outline rect
            batch.SetColor((unsigned char)255, (unsigned char)120, (unsigned char)80, (unsigned char)255);
            batch.DrawRect(420.f, 150.f, 140.f, 100.f, false);

            // Rotated filled rect — the interesting case: axis-aligned clip
            // rect against a rotated quad, needs Sutherland-Hodgman (not a
            // simple min/max test) to clip correctly.
            batch.SetColor((unsigned char)120, (unsigned char)255, (unsigned char)140, (unsigned char)255);
            batch.PushMatrix();
            batch.Translate(680.f, 200.f, 0.f);
            batch.Rotate(angle, 0.f, 0.f, 1.f);
            batch.DrawRect(-70.f, -50.f, 140.f, 100.f, true);
            batch.PopMatrix();

            // Rotated outline rect
            batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)120, (unsigned char)255);
            batch.PushMatrix();
            batch.Translate(920.f, 200.f, 0.f);
            batch.Rotate(-angle * 1.5f, 0.f, 0.f, 1.f);
            batch.DrawRect(-60.f, -60.f, 120.f, 120.f, false);
            batch.PopMatrix();

            // Diagonal lines across the whole screen
            batch.SetColor((unsigned char)200, (unsigned char)200, (unsigned char)255, (unsigned char)255);
            batch.DrawLine(0.f, 0.f, (float)W, (float)H);
            batch.DrawLine(0.f, (float)H, (float)W, 0.f);

            // Circle (outline), filled ellipse and filled polygon — all go
            // through the same EmitLine/EmitTriangle clip path as the rects.
            batch.SetColor((unsigned char)255, (unsigned char)160, (unsigned char)220, (unsigned char)255);
            batch.DrawCircle(300.f, 380.f, 70.f, 32);

            batch.SetColor((unsigned char)160, (unsigned char)255, (unsigned char)255, (unsigned char)255);
            batch.DrawEllipse(480.f, 380.f, 90.f, 60.f, true, 32);

            batch.SetColor((unsigned char)255, (unsigned char)220, (unsigned char)160, (unsigned char)255);
            batch.DrawPolygon(680.f, 380.f, 6, 70.f, angle, true);

            batch.SetColor((unsigned char)220, (unsigned char)160, (unsigned char)255, (unsigned char)255);
            batch.DrawRing(880.f, 380.f, 35.f, 70.f, true, 32);

            // Rotated textured quad — checks UV clip against a rotated quad
            // (DrawTexture/EmitTexturedTriangle path, same as GUI images will use).
            batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
            batch.PushMatrix();
            batch.Translate(300.f, 560.f, 0.f);
            batch.Rotate(angle * 2.f, 0.f, 0.f, 1.f);
            batch.DrawTexture(checkerTex, -70.f, -70.f, 140.f, 140.f);
            batch.PopMatrix();

            // Text — glyphs go through the same EmitTexturedTriangle path now,
            // so they clip too (needed for GUI text inside a scrolled widget).
            batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)255);
            batch.DrawText(500.f, 500.f, 24.f, "Clipped\ntext test\nline three");

            batch.ClearClipRect();

            // Draw the clip rect border itself, unclipped, so it's always
            // fully visible on top of the clipped content.
            batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)0, (unsigned char)255);
            batch.DrawRect(clipX, clipY, clipW, clipH, false);

            batch.DrawRenderBatch();
            window.swapBuffers();
            continue;
        }

        // ----------------------------------------------------------------
        // 3D pass — depth test ON
        // ----------------------------------------------------------------
        Mat4 proj = camera.getProjectionMatrix((float)W / (float)H);
        Mat4 view = camera.getViewMatrix();
        batch.SetProjection(proj * view);
        batch.SetDefault3DState();

        // Grid XZ
        batch.SetColor((unsigned char)55, (unsigned char)55, (unsigned char)65, (unsigned char)255);
        batch.DrawWireGrid(0.f, 20, 2.0f);

        // Axes at origin
        batch.DrawAxis(0.f, 0.f, 0.f, 2.f);

        // --- Row of wireframe shapes ---
        float wx = -6.f;

        // Wire Box
        batch.SetColor((unsigned char)200, (unsigned char)200, (unsigned char)80, (unsigned char)255);
        batch.PushMatrix();
        batch.Translate(wx, 1.f, 0.f);
        batch.Rotate(angle, 0.f, 1.f, 0.f);
        batch.DrawWireBox(-0.8f, -0.8f, -0.8f, 0.8f, 0.8f, 0.8f);
        batch.PopMatrix();

        // Wire Sphere
        wx += 3.f;
        batch.SetColor((unsigned char)100, (unsigned char)220, (unsigned char)100, (unsigned char)255);
        batch.PushMatrix();
        batch.Translate(wx, 1.f, 0.f);
        batch.Rotate(angle, 0.f, 1.f, 0.f);
        batch.DrawWireSphere(0.f, 0.f, 0.f, 0.9f, 20);
        batch.PopMatrix();

        // Wire Cylinder
        wx += 3.f;
        batch.SetColor((unsigned char)100, (unsigned char)180, (unsigned char)240, (unsigned char)255);
        batch.PushMatrix();
        batch.Translate(wx, 1.f, 0.f);
        batch.Rotate(angle, 0.f, 1.f, 0.f);
        batch.DrawWireCylinder(0.f, 0.f, 0.f, 0.7f, 1.6f, 20);
        batch.PopMatrix();

        // Wire Capsule
        wx += 3.f;
        batch.SetColor((unsigned char)240, (unsigned char)130, (unsigned char)90, (unsigned char)255);
        batch.PushMatrix();
        batch.Translate(wx, 1.f, 0.f);
        batch.Rotate(angle, 0.f, 1.f, 0.f);
        batch.DrawWireCapsule(0.f, 0.f, 0.f, 0.5f, 1.0f, 20);
        batch.PopMatrix();

        // --- Row of solid shapes (same X positions, Z = -4) ---
        wx = -6.f;

        // Solid Box
        batch.SetColor((unsigned char)180, (unsigned char)180, (unsigned char)60, (unsigned char)255);
        batch.PushMatrix();
        batch.Translate(wx, 1.f, -4.f);
        batch.Rotate(angle, 0.f, 1.f, 0.f);
        batch.DrawSolidBox(-0.8f, -0.8f, -0.8f, 0.8f, 0.8f, 0.8f);
        batch.PopMatrix();

        // Solid Sphere
        wx += 3.f;
        batch.SetColor((unsigned char)60, (unsigned char)200, (unsigned char)90, (unsigned char)255);
        batch.PushMatrix();
        batch.Translate(wx, 1.f, -4.f);
        batch.Rotate(angle, 0.f, 1.f, 0.f);
        batch.DrawSolidSphere(0.f, 0.f, 0.f, 0.9f, 10, 20);
        batch.PopMatrix();

        // Solid Cylinder
        wx += 3.f;
        batch.SetColor((unsigned char)60, (unsigned char)150, (unsigned char)220, (unsigned char)255);
        batch.PushMatrix();
        batch.Translate(wx, 1.f, -4.f);
        batch.Rotate(angle, 0.f, 1.f, 0.f);
        batch.DrawSolidCylinder(0.f, 0.f, 0.f, 0.7f, 1.6f, 20);
        batch.PopMatrix();

        // Solid Capsule
        wx += 3.f;
        batch.SetColor((unsigned char)220, (unsigned char)110, (unsigned char)70, (unsigned char)255);
        batch.PushMatrix();
        batch.Translate(wx, 1.f, -4.f);
        batch.Rotate(angle, 0.f, 1.f, 0.f);
        batch.DrawSolidCapsule(0.f, 0.f, 0.f, 0.5f, 1.0f, 6, 20);
        batch.PopMatrix();

        batch.DrawRenderBatch();

        // ----------------------------------------------------------------
        // 2D HUD — depth test OFF, ortho projection
        // ----------------------------------------------------------------
        Mat4 ortho = Mat4::Ortho(0.f, (float)W, (float)H, 0.f, -1.f, 1.f);
        batch.SetProjection(ortho);
        batch.SetDepthTest(false);
        batch.SetDepthWrite(false);
        batch.SetBlend(true);
        batch.SetCullFace(false);

        // FPS
        char buf[64];
        snprintf(buf, sizeof(buf), "FPS: %.0f", fps);
        batch.SetColor((unsigned char)255, (unsigned char)220, (unsigned char)60, (unsigned char)255);
        batch.DrawText(10.f, 10.f, 16.f, buf);

        // Labels for wire row
        batch.SetColor((unsigned char)255, (unsigned char)255, (unsigned char)255, (unsigned char)200);
        batch.DrawText(10.f,  36.f, 12.f, "Wire:  Box   Sphere  Cylinder  Capsule");
        batch.DrawText(10.f,  52.f, 12.f, "Solid: Box   Sphere  Cylinder  Capsule");

        // Controls hint
        batch.SetColor((unsigned char)160, (unsigned char)160, (unsigned char)160, (unsigned char)200);
        batch.DrawText(10.f, (float)H - 22.f, 12.f, "WASD move  RMB look  Shift sprint");

        batch.DrawRenderBatch();

        window.swapBuffers();
    }

    glDeleteTextures(1, &checkerTex);
    batch.Shutdown();
    window.destroy();
    return 0;
}
