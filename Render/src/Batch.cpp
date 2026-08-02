#include "Aurora/Batch.h"
#include "Aurora/GLStateCacheManager.h"
#include "font_data.h"

#include <algorithm>
#include <cstring>
#include <cstdio>
#include <cmath>

namespace Aurora
{

// Font atlas constants
static const int FONT_COLS = 16;
static const int FONT_ATLAS_W = 128;  // 16 cols * 8px
static const int FONT_ATLAS_H = 48;   // 6 rows * 8px

static const float PI = 3.14159265359f;
static const float DEG2RAD = PI / 180.0f;

// ---------------------------------------------------------------------------
// Shader sources. No #version/precision here - GpuProgram::compile() injects
// the right one for the active platform (desktop GLSL 330 core, GLES/WebGL
// 300 es + default precision), so the same source compiles everywhere.
// ---------------------------------------------------------------------------
static const char* VERTEX_SHADER_SOURCE = R"(#version 330 core
layout(location = 0) in vec3 a_position;
layout(location = 1) in vec2 a_texcoord;
layout(location = 2) in vec4 a_color;

uniform mat4 u_mvp;

out vec2 v_texcoord;
out vec4 v_color;

void main()
{
    gl_Position = u_mvp * vec4(a_position, 1.0);
    v_texcoord = a_texcoord;
    v_color = a_color;
}
)";

static const char* FRAGMENT_SHADER_SOURCE = R"(#version 330 core
in vec2 v_texcoord;
in vec4 v_color;

uniform sampler2D u_texture;
uniform vec4 u_tint;

out vec4 FragColor;

void main()
{
    vec4 texColor = texture(u_texture, v_texcoord);
    FragColor = texColor * v_color;
}
)";


// ---------------------------------------------------------------------------
// Constructor / Destructor
// ---------------------------------------------------------------------------

BatchRenderer::BatchRenderer()
    : mCurrentColor(0xFFFFFFFF)
    , mCurrentTextureId(0)
    , mCurrentMode(MODE_TRIANGLES)
    , mInBeginEnd(false)
    , mCurrentBlendMode(BLEND_ALPHA)
    , mDepthTestEnabled(false)
    , mDepthWriteEnabled(false)
    , mBlendEnabled(true)
    , mCullFaceEnabled(false)
    , mWindowWidth(800)
    , mWindowHeight(600)
    , mMvpLoc(-1)
    , mTexLoc(-1)
    , mVAO(0)
    , mVBO(nullptr)
    , mIBO(nullptr)
    , mProgram(nullptr)
    , mWhiteTexture(0)
    , mFontTexture(0)
    , mStateCache(nullptr)
    , mClipEnabled(false)
{
    memset(&mStats, 0, sizeof(mStats));
    memset(mCurrentTexcoord, 0, sizeof(mCurrentTexcoord));
    mProjection = Mat4();
    mCurrentMatrix = Mat4();
}

BatchRenderer::~BatchRenderer()
{
    Shutdown();
}

// ---------------------------------------------------------------------------
// Initialization
// ---------------------------------------------------------------------------

bool BatchRenderer::Init(const Config& config)
{
    mConfig = config;

    // Reserve capacity for vertex data
    mVertices.reserve(mConfig.maxVertices);
    mIndices.reserve(mConfig.maxVertices * 2); // Rough estimate
    mDrawCalls.reserve(mConfig.maxDrawCalls);

    // Reserve matrix stack
    mMatrixStack.reserve(mConfig.stackDepth);

    // GLStateCacheManager is a process-wide singleton, possibly shared with
    // a RenderSystem that already owns this GL context (initializeCache()
    // is idempotent specifically so whichever of RenderSystem::initialize()/
    // BatchRenderer::Init() runs first does the real reset, and the other
    // is a safe no-op instead of re-zeroing bookkeeping the first one - and
    // everything since - already relies on).
    mStateCache = &GLStateCacheManager::getSingleton();
    mStateCache->initializeCache();

    // Setup OpenGL objects
    SetupShaders();
    SetupBuffers();
    SetupTexture();
    SetupFontTexture();

    // Setup default state
    mStateCache->setBlend(mBlendEnabled);
    mStateCache->setBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    mStateCache->setDepthTest(mDepthTestEnabled);
    mStateCache->setDepthMask(mDepthWriteEnabled);
    mStateCache->setCullFace(mCullFaceEnabled);

    // Setup projection
    UpdateProjection();

    ResetStats();

    printf("BatchRenderer initialized: maxVertices=%zu, maxDrawCalls=%zu\n",
           mConfig.maxVertices, mConfig.maxDrawCalls);

    return true;
}

void BatchRenderer::Shutdown()
{
    if (mVBO) { mVBO->release(); delete mVBO; mVBO = nullptr; }
    if (mIBO) { mIBO->release(); delete mIBO; mIBO = nullptr; }
    // mProgram is owned by GpuProgramManager (created via linkProgram), so
    // we must NOT release/delete it here — otherwise removeAll() hits a
    // dangling pointer in its mLinkedPrograms map (use-after-free).
    mProgram = nullptr;
    if (mVAO) { glDeleteVertexArrays(1, &mVAO); mVAO = 0; }
    if (mWhiteTexture) { mStateCache->deleteGLTexture(GL_TEXTURE_2D, mWhiteTexture); mWhiteTexture = 0; }
    if (mFontTexture)
    {
        mStateCache->deleteGLTexture(GL_TEXTURE_2D, mFontTexture);
        mFontTexture = 0;
    }

    mVertices.clear();
    mIndices.clear();
    mDrawCalls.clear();
    mMatrixStack.clear();
}

// ---------------------------------------------------------------------------
// Window management
// ---------------------------------------------------------------------------

bool BatchRenderer::Resize(int width, int height)
{
    if (width <= 0 || height <= 0)
        return false;

    mWindowWidth = width;
    mWindowHeight = height;
    UpdateProjection();
 
    return true;
}

void BatchRenderer::GetWindowSize(int& width, int& height) const
{
    width = mWindowWidth;
    height = mWindowHeight;
}

// ---------------------------------------------------------------------------
// Transform stack (like rlgl)
// ---------------------------------------------------------------------------

void BatchRenderer::PushMatrix()
{
    if (mMatrixStack.size() < mConfig.stackDepth)
    {
        mMatrixStack.push_back(mCurrentMatrix);
    }
}

void BatchRenderer::PopMatrix()
{
    if (!mMatrixStack.empty())
    {
        mCurrentMatrix = mMatrixStack.back();
        mMatrixStack.pop_back();
    }
    else
    {
        mCurrentMatrix = Mat4();
    }
}

void BatchRenderer::LoadIdentity()
{
    mCurrentMatrix = Mat4();
}

void BatchRenderer::Translate(float x, float y, float z)
{
    mCurrentMatrix = mCurrentMatrix * Mat4::Translate(x, y, z);
}

void BatchRenderer::Rotate(float angleDeg, float axisX, float axisY, float axisZ)
{
    Vec3 axis(axisX, axisY, axisZ);
    float angleRad = angleDeg * (Pi / 180.0f);
    mCurrentMatrix = mCurrentMatrix * Mat4::Rotate(axis, angleRad);
}

void BatchRenderer::Scale(float x, float y, float z)
{
    mCurrentMatrix = mCurrentMatrix * Mat4::Scale(x, y, z);
}

// ---------------------------------------------------------------------------
// State management
// ---------------------------------------------------------------------------

void BatchRenderer::SetColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    mCurrentColor = PackColor(r, g, b, a);
}

void BatchRenderer::SetColor(float r, float g, float b, float a)
{
    mCurrentColor = PackColor(
        static_cast<unsigned char>(r * 255.0f + 0.5f),
        static_cast<unsigned char>(g * 255.0f + 0.5f),
        static_cast<unsigned char>(b * 255.0f + 0.5f),
        static_cast<unsigned char>(a * 255.0f + 0.5f)
    );
}

void BatchRenderer::SetTextureId(unsigned int textureId)
{
    if (mCurrentTextureId != textureId)
    {
        mCurrentTextureId = textureId;
        if (mConfig.enableProfiling)
        {
            mStats.textureSwitches++;
        }
    }
}

void BatchRenderer::SetBlendMode(BlendMode mode)
{
    if (mCurrentBlendMode != mode)
    {
        mCurrentBlendMode = mode;

        switch (mode)
        {
            case BLEND_ALPHA:
                mStateCache->setBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                break;
            case BLEND_ADDITIVE:
                mStateCache->setBlendFunc(GL_SRC_ALPHA, GL_ONE);
                break;
            case BLEND_MULTIPLIED:
                mStateCache->setBlendFunc(GL_DST_COLOR, GL_ZERO);
                break;
            case BLEND_ADD_COLORS:
                mStateCache->setBlendFunc(GL_SRC_COLOR, GL_DST_COLOR);
                break;
            case BLEND_SUBTRACT_COLORS:
                mStateCache->setBlendFunc(GL_SRC_COLOR, GL_ONE_MINUS_DST_COLOR);
                break;
            default:
                break;
        }
    }
}

void BatchRenderer::SetTexcoord(float u, float v)
{
    mCurrentTexcoord[0] = u;
    mCurrentTexcoord[1] = v;
}

void BatchRenderer::SetDefault3DState()
{
    mDepthTestEnabled = true;
    mDepthWriteEnabled = true;
    mBlendEnabled = false;
    mCullFaceEnabled = false;
}

// ---------------------------------------------------------------------------
// Soft clip
// ---------------------------------------------------------------------------

void BatchRenderer::SetClipRect(float x, float y, float width, float height)
{
    mClipRect.Set(x, y, width, height);
    mClipEnabled = true;
}

void BatchRenderer::SetClipRect(const FloatRect& rect)
{
    mClipRect = rect;
    mClipEnabled = true;
}

void BatchRenderer::ClearClipRect()
{
    mClipEnabled = false;
}

// Sutherland-Hodgman: clips a convex polygon (with UV) against the current
// clip rect, one half-plane at a time. `out` must hold at least inCount+4
// vertices (each pass can add at most one vertex per edge crossed). Returns
// the number of vertices written to `out` (0 if fully clipped away).
int BatchRenderer::ClipPolygonToRect(const ClipVertex* in, int inCount, ClipVertex* out) const
{
    const float minX = mClipRect.x;
    const float minY = mClipRect.y;
    const float maxX = mClipRect.x + mClipRect.width;
    const float maxY = mClipRect.y + mClipRect.height;

    ClipVertex tmp[16];
    const ClipVertex* src = in;
    int srcCount = inCount;

    // Each plane clips `src` -> `dst`, then dst becomes the next src.
    for (int plane = 0; plane < 4; ++plane)
    {
        ClipVertex* dst = (plane % 2 == 0) ? tmp : out;
        int dstCount = 0;

        for (int i = 0; i < srcCount; ++i)
        {
            const ClipVertex& cur  = src[i];
            const ClipVertex& prev = src[(i + srcCount - 1) % srcCount];

            bool curIn = false, prevIn = false;
            switch (plane)
            {
                case 0: curIn = cur.x >= minX; prevIn = prev.x >= minX; break; // left
                case 1: curIn = cur.x <= maxX; prevIn = prev.x <= maxX; break; // right
                case 2: curIn = cur.y >= minY; prevIn = prev.y >= minY; break; // top
                case 3: curIn = cur.y <= maxY; prevIn = prev.y <= maxY; break; // bottom
            }

            if (curIn != prevIn)
            {
                // Edge crosses the plane — interpolate the intersection point.
                float t = 0.f;
                switch (plane)
                {
                    case 0: t = (minX - prev.x) / (cur.x - prev.x); break;
                    case 1: t = (maxX - prev.x) / (cur.x - prev.x); break;
                    case 2: t = (minY - prev.y) / (cur.y - prev.y); break;
                    case 3: t = (maxY - prev.y) / (cur.y - prev.y); break;
                }
                ClipVertex isect;
                isect.x = prev.x + t * (cur.x - prev.x);
                isect.y = prev.y + t * (cur.y - prev.y);
                isect.u = prev.u + t * (cur.u - prev.u);
                isect.v = prev.v + t * (cur.v - prev.v);
                if (dstCount < 16) dst[dstCount++] = isect;
            }
            if (curIn)
            {
                if (dstCount < 16) dst[dstCount++] = cur;
            }
        }

        src = dst;
        srcCount = dstCount;
        if (srcCount == 0) return 0;
    }

    // If we ended on `tmp` (odd number of planes before the last), copy to out.
    if (src == tmp)
    {
        for (int i = 0; i < srcCount; ++i) out[i] = tmp[i];
    }
    return srcCount;
}

// Liang-Barsky line-clip against the current clip rect. Returns false if the
// segment lies entirely outside (nothing to draw).
bool BatchRenderer::ClipSegmentToRect(float& x0, float& y0, float& x1, float& y1) const
{
    const float minX = mClipRect.x;
    const float minY = mClipRect.y;
    const float maxX = mClipRect.x + mClipRect.width;
    const float maxY = mClipRect.y + mClipRect.height;

    float dx = x1 - x0;
    float dy = y1 - y0;
    float tMin = 0.f, tMax = 1.f;

    float p[4] = { -dx, dx, -dy, dy };
    float q[4] = { x0 - minX, maxX - x0, y0 - minY, maxY - y0 };

    for (int i = 0; i < 4; ++i)
    {
        if (p[i] == 0.f)
        {
            if (q[i] < 0.f) return false; // parallel and outside
        }
        else
        {
            float t = q[i] / p[i];
            if (p[i] < 0.f) tMin = Max(tMin, t);
            else            tMax = Min(tMax, t);
        }
    }

    if (tMin > tMax) return false;

    float nx0 = x0 + tMin * dx, ny0 = y0 + tMin * dy;
    float nx1 = x0 + tMax * dx, ny1 = y0 + tMax * dy;
    x0 = nx0; y0 = ny0; x1 = nx1; y1 = ny1;
    return true;
}

void BatchRenderer::SubmitClippedQuad(float x0, float y0, float x1, float y1,
                                      float x2, float y2, float x3, float y3)
{
    ClipVertex in[4] = {
        { x0, y0, 0.f, 0.f },
        { x1, y1, 1.f, 0.f },
        { x2, y2, 1.f, 1.f },
        { x3, y3, 0.f, 1.f },
    };
    ClipVertex out[16];
    int n = ClipPolygonToRect(in, 4, out);
    if (n < 3) return;

    // Fan-triangulate the resulting convex polygon.
    for (int i = 1; i + 1 < n; ++i)
    {
        SubmitVertex(out[0].x, out[0].y, 0.f, out[0].u, out[0].v);
        SubmitVertex(out[i].x, out[i].y, 0.f, out[i].u, out[i].v);
        SubmitVertex(out[i + 1].x, out[i + 1].y, 0.f, out[i + 1].u, out[i + 1].v);
    }
}

void BatchRenderer::SubmitClippedLine(float x0, float y0, float x1, float y1)
{
    if (!ClipSegmentToRect(x0, y0, x1, y1)) return;
    SubmitVertex(x0, y0, 0.f);
    SubmitVertex(x1, y1, 0.f);
}

void BatchRenderer::EmitLine(float x0, float y0, float x1, float y1)
{
    if (mClipEnabled)
    {
        float z0 = 0.f, z1 = 0.f;
        ApplyTransform(x0, y0, z0);
        ApplyTransform(x1, y1, z1);
        SubmitClippedLine(x0, y0, x1, y1);
    }
    else
    {
        Vertex2(x0, y0);
        Vertex2(x1, y1);
    }
}

void BatchRenderer::EmitTriangle(float x0, float y0, float x1, float y1, float x2, float y2)
{
    EmitTexturedTriangle(x0, y0, 0.f, 0.f, x1, y1, 0.f, 0.f, x2, y2, 0.f, 0.f);
}

void BatchRenderer::EmitTexturedTriangle(float x0, float y0, float u0, float v0,
                                         float x1, float y1, float u1, float v1,
                                         float x2, float y2, float u2, float v2)
{
    if (mClipEnabled)
    {
        float z0 = 0.f, z1 = 0.f, z2 = 0.f;
        ApplyTransform(x0, y0, z0);
        ApplyTransform(x1, y1, z1);
        ApplyTransform(x2, y2, z2);

        ClipVertex in[3] = { { x0, y0, u0, v0 }, { x1, y1, u1, v1 }, { x2, y2, u2, v2 } };
        ClipVertex out[16];
        int n = ClipPolygonToRect(in, 3, out);
        for (int i = 1; i + 1 < n; ++i)
        {
            SubmitVertex(out[0].x, out[0].y, 0.f, out[0].u, out[0].v);
            SubmitVertex(out[i].x, out[i].y, 0.f, out[i].u, out[i].v);
            SubmitVertex(out[i + 1].x, out[i + 1].y, 0.f, out[i + 1].u, out[i + 1].v);
        }
    }
    else
    {
        SetTexcoord(u0, v0); Vertex2(x0, y0);
        SetTexcoord(u1, v1); Vertex2(x1, y1);
        SetTexcoord(u2, v2); Vertex2(x2, y2);
    }
}

// ---------------------------------------------------------------------------
// Immediate mode vertex submission
// ---------------------------------------------------------------------------

void BatchRenderer::Vertex2(float x, float y)
{
    Vertex3(x, y, 0.0f);
}

void BatchRenderer::Vertex3(float x, float y, float z)
{
    if (!mInBeginEnd)
        return;

    // Apply current transform
    ApplyTransform(x, y, z);

    // Add vertex
    Vertex v;
    v.x = x; v.y = y; v.z = z;
    v.u = mCurrentTexcoord[0];
    v.v = mCurrentTexcoord[1];
    UnpackColor(mCurrentColor, v.r, v.g, v.b, v.a);

    mVertices.push_back(v);

    // Check capacity and flush if needed
    if (mVertices.size() >= mConfig.maxVertices)
    {
        FlushBatch();
    }
}

// ---------------------------------------------------------------------------
// Drawing primitives (immediate mode style)
// ---------------------------------------------------------------------------

void BatchRenderer::Begin(int mode)
{
    if (mInBeginEnd)
    {
        printf("Warning: BatchRenderer::Begin() called without End()\n");
        End();
    }

    mInBeginEnd = true;
    mCurrentMode = mode;

    // Start new draw call if mode, texture, or render state changed since the
    // last one — this makes state flag changes (SetDepthTest/SetBlend/...)
    // take effect immediately per draw call, regardless of flush timing.
    if (mDrawCalls.empty() ||
        mDrawCalls.back().mode != mode ||
        mDrawCalls.back().textureId != mCurrentTextureId ||
        mDrawCalls.back().depthTest != mDepthTestEnabled ||
        mDrawCalls.back().depthWrite != mDepthWriteEnabled ||
        mDrawCalls.back().blend != mBlendEnabled ||
        mDrawCalls.back().cullFace != mCullFaceEnabled)
    {
        DrawCall call;
        call.mode = mode;
        call.vertexCount = 0;
        call.vertexAlignment = mVertices.size();  // vertices before this draw call
        call.textureId = mCurrentTextureId;
        call.depthTest = mDepthTestEnabled;
        call.depthWrite = mDepthWriteEnabled;
        call.blend = mBlendEnabled;
        call.cullFace = mCullFaceEnabled;
        mDrawCalls.push_back(call);
    }
}

void BatchRenderer::End()
{
    if (!mInBeginEnd)
        return;

    mInBeginEnd = false;

    // Update current draw call vertex count
    if (!mDrawCalls.empty())
    {
        mDrawCalls.back().vertexCount = mVertices.size() - mDrawCalls.back().vertexAlignment;
    }
}

void BatchRenderer::DrawLine(float x0, float y0, float x1, float y1)
{
    SetTextureId(mWhiteTexture);
    Begin(MODE_LINES);
    if (mClipEnabled)
    {
        float z = 0.f;
        ApplyTransform(x0, y0, z); z = 0.f;
        ApplyTransform(x1, y1, z);
        SubmitClippedLine(x0, y0, x1, y1);
    }
    else
    {
        Vertex2(x0, y0);
        Vertex2(x1, y1);
    }
    End();
}

void BatchRenderer::DrawTriangle(float x1, float y1, float x2, float y2, float x3, float y3)
{
    SetTextureId(mWhiteTexture);
    Begin(MODE_TRIANGLES);
    EmitTriangle(x1, y1, x2, y2, x3, y3);
    End();
}

void BatchRenderer::DrawRect(float x, float y, float width, float height, bool fill)
{
    SetTextureId(mWhiteTexture);
    if (fill)
    {
        Begin(MODE_TRIANGLES);
        if (mClipEnabled)
        {
            float x0 = x,         y0 = y,          z0 = 0.f;
            float x1 = x + width, y1 = y,          z1 = 0.f;
            float x2 = x + width, y2 = y + height, z2 = 0.f;
            float x3 = x,         y3 = y + height, z3 = 0.f;
            ApplyTransform(x0, y0, z0);
            ApplyTransform(x1, y1, z1);
            ApplyTransform(x2, y2, z2);
            ApplyTransform(x3, y3, z3);
            SubmitClippedQuad(x0, y0, x1, y1, x2, y2, x3, y3);
        }
        else
        {
            Vertex2(x, y);
            Vertex2(x + width, y);
            Vertex2(x, y + height);
            Vertex2(x + width, y);
            Vertex2(x + width, y + height);
            Vertex2(x, y + height);
        }
        End();
    }
    else
    {
        Begin(MODE_LINES);
        if (mClipEnabled)
        {
            float corners[4][2] = {
                { x, y }, { x + width, y }, { x + width, y + height }, { x, y + height }
            };
            for (int i = 0; i < 4; ++i)
            {
                float x0 = corners[i][0],           y0 = corners[i][1],           z0 = 0.f;
                float x1 = corners[(i + 1) % 4][0], y1 = corners[(i + 1) % 4][1], z1 = 0.f;
                ApplyTransform(x0, y0, z0);
                ApplyTransform(x1, y1, z1);
                SubmitClippedLine(x0, y0, x1, y1);
            }
        }
        else
        {
            Vertex2(x, y);
            Vertex2(x + width, y);
            Vertex2(x + width, y);
            Vertex2(x + width, y + height);
            Vertex2(x + width, y + height);
            Vertex2(x, y + height);
            Vertex2(x, y + height);
            Vertex2(x, y);
        }
        End();
    }
}

void BatchRenderer::DrawQuad(float x, float y, float width, float height)
{
    SetTextureId(mWhiteTexture);
    Begin(MODE_QUADS);
    Vertex2(x, y);
    Vertex2(x + width, y);
    Vertex2(x + width, y + height);
    Vertex2(x, y + height);
    End();
}

void BatchRenderer::DrawCircle(float cx, float cy, float radius, int segments)
{
    SetTextureId(mWhiteTexture);
    Begin(MODE_LINES);
    for (int i = 0; i < segments; ++i)
    {
        float angle1 = (float)i * 2.0f * PI / (float)segments;
        float angle2 = (float)(i + 1) * 2.0f * PI / (float)segments;

        float x1 = cx + cosf(angle1) * radius;
        float y1 = cy + sinf(angle1) * radius;
        float x2 = cx + cosf(angle2) * radius;
        float y2 = cy + sinf(angle2) * radius;

        EmitLine(x1, y1, x2, y2);
    }
    End();
}

void BatchRenderer::DrawPolyline(const float* xyPairs, int pointCount)
{
    if (!xyPairs || pointCount < 2)
        return;

    SetTextureId(mWhiteTexture);
    Begin(MODE_LINES);
    for (int i = 0; i < pointCount - 1; ++i)
    {
        EmitLine(xyPairs[i * 2], xyPairs[i * 2 + 1], xyPairs[(i + 1) * 2], xyPairs[(i + 1) * 2 + 1]);
    }
    End();
}

void BatchRenderer::DrawThickLine(float x0, float y0, float x1, float y1, float thickness)
{
    float dx = x1 - x0, dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    if (len <= 0.0f) return;
    float nx = -dy / len * thickness * 0.5f;
    float ny =  dx / len * thickness * 0.5f;
    SetTextureId(mWhiteTexture);
    Begin(MODE_TRIANGLES);
    EmitTriangle(x0 + nx, y0 + ny, x0 - nx, y0 - ny, x1 - nx, y1 - ny);
    EmitTriangle(x0 + nx, y0 + ny, x1 - nx, y1 - ny, x1 + nx, y1 + ny);
    End();
}

void BatchRenderer::DrawEllipse(float cx, float cy, float rx, float ry, bool fill, int segments)
{
    if (segments < 3) segments = 3;
    float step = 2.0f * PI / (float)segments;
    SetTextureId(mWhiteTexture);
    if (fill)
    {
        Begin(MODE_TRIANGLES);
        for (int i = 0; i < segments; ++i)
        {
            float a0 = i * step, a1 = (i + 1) * step;
            EmitTriangle(cx, cy,
                         cx + rx * cosf(a0), cy + ry * sinf(a0),
                         cx + rx * cosf(a1), cy + ry * sinf(a1));
        }
        End();
    }
    else
    {
        Begin(MODE_LINES);
        for (int i = 0; i < segments; ++i)
        {
            float a0 = i * step, a1 = (i + 1) * step;
            EmitLine(cx + rx * cosf(a0), cy + ry * sinf(a0),
                     cx + rx * cosf(a1), cy + ry * sinf(a1));
        }
        End();
    }
}

void BatchRenderer::DrawArc(float cx, float cy, float radius, float startDeg, float endDeg, int segments)
{
    if (segments < 1) segments = 1;
    float a0 = startDeg * DEG2RAD;
    float step = (endDeg - startDeg) * DEG2RAD / (float)segments;
    SetTextureId(mWhiteTexture);
    Begin(MODE_LINES);
    for (int i = 0; i < segments; ++i)
    {
        float t0 = a0 + i * step, t1 = a0 + (i + 1) * step;
        EmitLine(cx + radius * cosf(t0), cy + radius * sinf(t0),
                 cx + radius * cosf(t1), cy + radius * sinf(t1));
    }
    End();
}

void BatchRenderer::DrawRing(float cx, float cy, float rInner, float rOuter, bool fill, int segments)
{
    if (segments < 3) segments = 3;
    float step = 2.0f * PI / (float)segments;
    SetTextureId(mWhiteTexture);
    if (fill)
    {
        Begin(MODE_TRIANGLES);
        for (int i = 0; i < segments; ++i)
        {
            float a0 = i * step, a1 = (i + 1) * step;
            float ix0 = cx + rInner * cosf(a0), iy0 = cy + rInner * sinf(a0);
            float ox0 = cx + rOuter * cosf(a0), oy0 = cy + rOuter * sinf(a0);
            float ix1 = cx + rInner * cosf(a1), iy1 = cy + rInner * sinf(a1);
            float ox1 = cx + rOuter * cosf(a1), oy1 = cy + rOuter * sinf(a1);
            EmitTriangle(ix0, iy0, ox0, oy0, ox1, oy1);
            EmitTriangle(ix0, iy0, ox1, oy1, ix1, iy1);
        }
        End();
    }
    else
    {
        DrawCircle(cx, cy, rInner, segments);
        DrawCircle(cx, cy, rOuter, segments);
    }
}

void BatchRenderer::DrawPolygon(float cx, float cy, int sides, float radius, float rotDeg, bool fill)
{
    if (sides < 3) sides = 3;
    float step = 2.0f * PI / (float)sides;
    float rot  = rotDeg * DEG2RAD;
    SetTextureId(mWhiteTexture);
    if (fill)
    {
        Begin(MODE_TRIANGLES);
        for (int i = 0; i < sides; ++i)
        {
            float a0 = rot + i * step, a1 = rot + (i + 1) * step;
            EmitTriangle(cx, cy,
                         cx + radius * cosf(a0), cy + radius * sinf(a0),
                         cx + radius * cosf(a1), cy + radius * sinf(a1));
        }
        End();
    }
    else
    {
        Begin(MODE_LINES);
        for (int i = 0; i < sides; ++i)
        {
            float a0 = rot + i * step, a1 = rot + (i + 1) * step;
            EmitLine(cx + radius * cosf(a0), cy + radius * sinf(a0),
                     cx + radius * cosf(a1), cy + radius * sinf(a1));
        }
        End();
    }
}

// ---------------------------------------------------------------------------
// 3D debug primitives
// ---------------------------------------------------------------------------

void BatchRenderer::DrawLine3D(float x0, float y0, float z0, float x1, float y1, float z1)
{
    SetTextureId(mWhiteTexture);
    Begin(MODE_LINES);
    Vertex3(x0, y0, z0);
    Vertex3(x1, y1, z1);
    End();
}

void BatchRenderer::DrawWireBox(float minX, float minY, float minZ,
                                float maxX, float maxY, float maxZ)
{
    SetTextureId(mWhiteTexture);
    Begin(MODE_LINES);
    // Bottom face
    Vertex3(minX, minY, minZ); Vertex3(maxX, minY, minZ);
    Vertex3(maxX, minY, minZ); Vertex3(maxX, minY, maxZ);
    Vertex3(maxX, minY, maxZ); Vertex3(minX, minY, maxZ);
    Vertex3(minX, minY, maxZ); Vertex3(minX, minY, minZ);
    // Top face
    Vertex3(minX, maxY, minZ); Vertex3(maxX, maxY, minZ);
    Vertex3(maxX, maxY, minZ); Vertex3(maxX, maxY, maxZ);
    Vertex3(maxX, maxY, maxZ); Vertex3(minX, maxY, maxZ);
    Vertex3(minX, maxY, maxZ); Vertex3(minX, maxY, minZ);
    // Verticals
    Vertex3(minX, minY, minZ); Vertex3(minX, maxY, minZ);
    Vertex3(maxX, minY, minZ); Vertex3(maxX, maxY, minZ);
    Vertex3(maxX, minY, maxZ); Vertex3(maxX, maxY, maxZ);
    Vertex3(minX, minY, maxZ); Vertex3(minX, maxY, maxZ);
    End();
}

void BatchRenderer::DrawWireSphere(float cx, float cy, float cz, float radius, int segments)
{
    float step = 2.0f * PI / (float)segments;
    SetTextureId(mWhiteTexture);
    Begin(MODE_LINES);
    for (int i = 0; i < segments; ++i)
    {
        float a0 = i * step, a1 = (i + 1) * step;
        Vertex3(cx + radius * cosf(a0), cy + radius * sinf(a0), cz);
        Vertex3(cx + radius * cosf(a1), cy + radius * sinf(a1), cz);
        Vertex3(cx + radius * cosf(a0), cy, cz + radius * sinf(a0));
        Vertex3(cx + radius * cosf(a1), cy, cz + radius * sinf(a1));
        Vertex3(cx, cy + radius * sinf(a0), cz + radius * cosf(a0));
        Vertex3(cx, cy + radius * sinf(a1), cz + radius * cosf(a1));
    }
    End();
}

void BatchRenderer::DrawWireCylinder(float cx, float cy, float cz, float radius, float height, int segments)
{
    float halfH = height * 0.5f;
    float step  = 2.0f * PI / (float)segments;
    SetTextureId(mWhiteTexture);
    Begin(MODE_LINES);
    for (int i = 0; i < segments; ++i)
    {
        float a0 = i * step, a1 = (i + 1) * step;
        float x0 = radius * cosf(a0), z0 = radius * sinf(a0);
        float x1 = radius * cosf(a1), z1 = radius * sinf(a1);
        // bottom ring
        Vertex3(cx + x0, cy - halfH, cz + z0); Vertex3(cx + x1, cy - halfH, cz + z1);
        // top ring
        Vertex3(cx + x0, cy + halfH, cz + z0); Vertex3(cx + x1, cy + halfH, cz + z1);
    }
    // 4 vertical lines
    for (int i = 0; i < 4; ++i)
    {
        float a = i * (PI * 0.5f);
        Vertex3(cx + radius * cosf(a), cy - halfH, cz + radius * sinf(a));
        Vertex3(cx + radius * cosf(a), cy + halfH, cz + radius * sinf(a));
    }
    End();
}

void BatchRenderer::DrawWireCapsule(float cx, float cy, float cz, float radius, float height, int segments)
{
    float halfH  = height * 0.5f;
    float step   = 2.0f * PI / (float)segments;
    int   hsegs  = segments / 2;
    float hstep  = PI / (float)hsegs; // full meridian (equator -> pole -> equator)

    SetTextureId(mWhiteTexture);
    Begin(MODE_LINES);
    // Cylinder rings
    for (int i = 0; i < segments; ++i)
    {
        float a0 = i * step, a1 = (i + 1) * step;
        Vertex3(cx + radius * cosf(a0), cy - halfH, cz + radius * sinf(a0));
        Vertex3(cx + radius * cosf(a1), cy - halfH, cz + radius * sinf(a1));
        Vertex3(cx + radius * cosf(a0), cy + halfH, cz + radius * sinf(a0));
        Vertex3(cx + radius * cosf(a1), cy + halfH, cz + radius * sinf(a1));
    }
    // 4 vertical lines
    for (int i = 0; i < 4; ++i)
    {
        float a = i * (PI * 0.5f);
        Vertex3(cx + radius * cosf(a), cy - halfH, cz + radius * sinf(a));
        Vertex3(cx + radius * cosf(a), cy + halfH, cz + radius * sinf(a));
    }
    // Top hemisphere — full meridians through the pole (XZ front/back and left/right),
    // matching the equator points used by the vertical lines above.
    for (int i = 0; i < hsegs; ++i)
    {
        float t0 = i * hstep, t1 = (i + 1) * hstep;
        Vertex3(cx + radius * cosf(t0), cy + halfH + radius * sinf(t0), cz);
        Vertex3(cx + radius * cosf(t1), cy + halfH + radius * sinf(t1), cz);
        Vertex3(cx, cy + halfH + radius * sinf(t0), cz + radius * cosf(t0));
        Vertex3(cx, cy + halfH + radius * sinf(t1), cz + radius * cosf(t1));
    }
    // Bottom hemisphere — mirrored meridians, dome hanging below.
    for (int i = 0; i < hsegs; ++i)
    {
        float t0 = i * hstep, t1 = (i + 1) * hstep;
        Vertex3(cx + radius * cosf(t0), cy - halfH - radius * sinf(t0), cz);
        Vertex3(cx + radius * cosf(t1), cy - halfH - radius * sinf(t1), cz);
        Vertex3(cx, cy - halfH - radius * sinf(t0), cz + radius * cosf(t0));
        Vertex3(cx, cy - halfH - radius * sinf(t1), cz + radius * cosf(t1));
    }
    End();
}

void BatchRenderer::DrawSolidBox(float minX, float minY, float minZ, float maxX, float maxY, float maxZ)
{
    SetTextureId(mWhiteTexture);
    Begin(MODE_TRIANGLES);
    // Bottom (Y-)
    Vertex3(minX,minY,minZ); Vertex3(maxX,minY,maxZ); Vertex3(maxX,minY,minZ);
    Vertex3(minX,minY,minZ); Vertex3(minX,minY,maxZ); Vertex3(maxX,minY,maxZ);
    // Top (Y+)
    Vertex3(minX,maxY,minZ); Vertex3(maxX,maxY,minZ); Vertex3(maxX,maxY,maxZ);
    Vertex3(minX,maxY,minZ); Vertex3(maxX,maxY,maxZ); Vertex3(minX,maxY,maxZ);
    // Front (Z-)
    Vertex3(minX,minY,minZ); Vertex3(maxX,maxY,minZ); Vertex3(minX,maxY,minZ);
    Vertex3(minX,minY,minZ); Vertex3(maxX,minY,minZ); Vertex3(maxX,maxY,minZ);
    // Back (Z+)
    Vertex3(minX,minY,maxZ); Vertex3(minX,maxY,maxZ); Vertex3(maxX,maxY,maxZ);
    Vertex3(minX,minY,maxZ); Vertex3(maxX,maxY,maxZ); Vertex3(maxX,minY,maxZ);
    // Left (X-)
    Vertex3(minX,minY,minZ); Vertex3(minX,maxY,maxZ); Vertex3(minX,minY,maxZ);
    Vertex3(minX,minY,minZ); Vertex3(minX,maxY,minZ); Vertex3(minX,maxY,maxZ);
    // Right (X+)
    Vertex3(maxX,minY,minZ); Vertex3(maxX,minY,maxZ); Vertex3(maxX,maxY,maxZ);
    Vertex3(maxX,minY,minZ); Vertex3(maxX,maxY,maxZ); Vertex3(maxX,maxY,minZ);
    End();
}

void BatchRenderer::DrawSolidSphere(float cx, float cy, float cz, float radius, int rings, int segments)
{
    float rstep = PI / (float)rings;
    float sstep = 2.0f * PI / (float)segments;
    SetTextureId(mWhiteTexture);
    Begin(MODE_TRIANGLES);
    for (int r = 0; r < rings; ++r)
    {
        float phi0 = r * rstep, phi1 = (r + 1) * rstep;
        for (int s = 0; s < segments; ++s)
        {
            float th0 = s * sstep, th1 = (s + 1) * sstep;
            float x00 = radius * sinf(phi0) * cosf(th0), y00 = radius * cosf(phi0), z00 = radius * sinf(phi0) * sinf(th0);
            float x10 = radius * sinf(phi1) * cosf(th0), y10 = radius * cosf(phi1), z10 = radius * sinf(phi1) * sinf(th0);
            float x01 = radius * sinf(phi0) * cosf(th1), y01 = radius * cosf(phi0), z01 = radius * sinf(phi0) * sinf(th1);
            float x11 = radius * sinf(phi1) * cosf(th1), y11 = radius * cosf(phi1), z11 = radius * sinf(phi1) * sinf(th1);
            Vertex3(cx+x00,cy+y00,cz+z00); Vertex3(cx+x10,cy+y10,cz+z10); Vertex3(cx+x11,cy+y11,cz+z11);
            Vertex3(cx+x00,cy+y00,cz+z00); Vertex3(cx+x11,cy+y11,cz+z11); Vertex3(cx+x01,cy+y01,cz+z01);
        }
    }
    End();
}

void BatchRenderer::DrawSolidCylinder(float cx, float cy, float cz, float radius, float height, int segments)
{
    float halfH = height * 0.5f;
    float step  = 2.0f * PI / (float)segments;
    SetTextureId(mWhiteTexture);
    Begin(MODE_TRIANGLES);
    for (int i = 0; i < segments; ++i)
    {
        float a0 = i * step, a1 = (i + 1) * step;
        float x0 = radius * cosf(a0), z0 = radius * sinf(a0);
        float x1 = radius * cosf(a1), z1 = radius * sinf(a1);
        // side
        Vertex3(cx+x0,cy-halfH,cz+z0); Vertex3(cx+x1,cy-halfH,cz+z1); Vertex3(cx+x1,cy+halfH,cz+z1);
        Vertex3(cx+x0,cy-halfH,cz+z0); Vertex3(cx+x1,cy+halfH,cz+z1); Vertex3(cx+x0,cy+halfH,cz+z0);
        // bottom cap
        Vertex3(cx,cy-halfH,cz); Vertex3(cx+x1,cy-halfH,cz+z1); Vertex3(cx+x0,cy-halfH,cz+z0);
        // top cap
        Vertex3(cx,cy+halfH,cz); Vertex3(cx+x0,cy+halfH,cz+z0); Vertex3(cx+x1,cy+halfH,cz+z1);
    }
    End();
}

void BatchRenderer::DrawSolidCapsule(float cx, float cy, float cz, float radius, float height, int rings, int segments)
{
    float halfH  = height * 0.5f;
    float sstep  = 2.0f * PI / (float)segments;
    float hstep  = (PI * 0.5f) / (float)rings;

    SetTextureId(mWhiteTexture);
    Begin(MODE_TRIANGLES);
    // Cylinder side
    for (int i = 0; i < segments; ++i)
    {
        float a0 = i * sstep, a1 = (i + 1) * sstep;
        float x0 = radius * cosf(a0), z0 = radius * sinf(a0);
        float x1 = radius * cosf(a1), z1 = radius * sinf(a1);
        Vertex3(cx+x0,cy-halfH,cz+z0); Vertex3(cx+x1,cy-halfH,cz+z1); Vertex3(cx+x1,cy+halfH,cz+z1);
        Vertex3(cx+x0,cy-halfH,cz+z0); Vertex3(cx+x1,cy+halfH,cz+z1); Vertex3(cx+x0,cy+halfH,cz+z0);
    }
    // Top hemisphere (theta 0..PI/2, offset +halfH)
    for (int r = 0; r < rings; ++r)
    {
        float t0 = r * hstep, t1 = (r + 1) * hstep;
        for (int s = 0; s < segments; ++s)
        {
            float a0 = s * sstep, a1 = (s + 1) * sstep;
            float x00=radius*sinf(t0)*cosf(a0), y00=radius*cosf(t0), z00=radius*sinf(t0)*sinf(a0);
            float x10=radius*sinf(t1)*cosf(a0), y10=radius*cosf(t1), z10=radius*sinf(t1)*sinf(a0);
            float x01=radius*sinf(t0)*cosf(a1), y01=radius*cosf(t0), z01=radius*sinf(t0)*sinf(a1);
            float x11=radius*sinf(t1)*cosf(a1), y11=radius*cosf(t1), z11=radius*sinf(t1)*sinf(a1);
            Vertex3(cx+x00,cy+halfH+y00,cz+z00); Vertex3(cx+x10,cy+halfH+y10,cz+z10); Vertex3(cx+x11,cy+halfH+y11,cz+z11);
            Vertex3(cx+x00,cy+halfH+y00,cz+z00); Vertex3(cx+x11,cy+halfH+y11,cz+z11); Vertex3(cx+x01,cy+halfH+y01,cz+z01);
        }
    }
    // Bottom hemisphere (theta PI/2..PI, offset -halfH)
    for (int r = 0; r < rings; ++r)
    {
        float t0 = PI*0.5f + r*hstep, t1 = PI*0.5f + (r+1)*hstep;
        for (int s = 0; s < segments; ++s)
        {
            float a0 = s * sstep, a1 = (s + 1) * sstep;
            float x00=radius*sinf(t0)*cosf(a0), y00=radius*cosf(t0), z00=radius*sinf(t0)*sinf(a0);
            float x10=radius*sinf(t1)*cosf(a0), y10=radius*cosf(t1), z10=radius*sinf(t1)*sinf(a0);
            float x01=radius*sinf(t0)*cosf(a1), y01=radius*cosf(t0), z01=radius*sinf(t0)*sinf(a1);
            float x11=radius*sinf(t1)*cosf(a1), y11=radius*cosf(t1), z11=radius*sinf(t1)*sinf(a1);
            Vertex3(cx+x00,cy-halfH+y00,cz+z00); Vertex3(cx+x10,cy-halfH+y10,cz+z10); Vertex3(cx+x11,cy-halfH+y11,cz+z11);
            Vertex3(cx+x00,cy-halfH+y00,cz+z00); Vertex3(cx+x11,cy-halfH+y11,cz+z11); Vertex3(cx+x01,cy-halfH+y01,cz+z01);
        }
    }
    End();
}

void BatchRenderer::DrawAxis(float x, float y, float z, float size)
{
    unsigned int savedColor = mCurrentColor;
    SetTextureId(mWhiteTexture);

    // X - red
    SetColor((unsigned char)255, (unsigned char)0, (unsigned char)0, (unsigned char)255);
    Begin(MODE_LINES); Vertex3(x, y, z); Vertex3(x + size, y, z); End();
    // Y - green
    SetColor((unsigned char)0, (unsigned char)255, (unsigned char)0, (unsigned char)255);
    Begin(MODE_LINES); Vertex3(x, y, z); Vertex3(x, y + size, z); End();
    // Z - blue
    SetColor((unsigned char)0, (unsigned char)0, (unsigned char)255, (unsigned char)255);
    Begin(MODE_LINES); Vertex3(x, y, z); Vertex3(x, y, z + size); End();

    mCurrentColor = savedColor;
}

void BatchRenderer::DrawWireGrid(float y, int slices, float spacing, bool axes)
{
    slices = slices < 1 ? 1 : slices;
    const float half = (float)slices * spacing * 0.5f;

    SetTextureId(mWhiteTexture);
    Begin(MODE_LINES);
    for (int i = 0; i <= slices; ++i)
    {
        const float offset = -half + (float)i * spacing;
        const bool center = axes && fabsf(offset) < 0.0001f;

        if (center) SetColor(0.8f, 0.2f, 0.2f, 1.0f);
        else SetColor(0.45f, 0.45f, 0.45f, 1.0f);
        Vertex3(offset, y, -half); Vertex3(offset, y, half);

        if (center) SetColor(0.2f, 0.8f, 0.2f, 1.0f);
        else SetColor(0.45f, 0.45f, 0.45f, 1.0f);
        Vertex3(-half, y, offset); Vertex3(half, y, offset);
    }
    End();
    if (axes) SetColor(1.0f, 1.0f, 1.0f, 1.0f);
}

void BatchRenderer::DrawTexture(unsigned int textureId,
                                 float dstX, float dstY, float dstW, float dstH,
                                 float srcX, float srcY, float srcW, float srcH,
                                 float pivotX, float pivotY, float rotationDeg)
{
    SetTextureId(textureId);

    if (rotationDeg != 0.0f)
    {
        PushMatrix();
        Translate(dstX + pivotX, dstY + pivotY);
        Rotate(rotationDeg, 0.0f, 0.0f, 1.0f);
        Translate(-pivotX, -pivotY);
        dstX = 0.0f;
        dstY = 0.0f;
    }

    Begin(MODE_TRIANGLES);

    float u0 = srcX, v0 = srcY;
    float u1 = srcX + srcW, v1 = srcY + srcH;

    if (srcW == 0.0f || srcH == 0.0f)
    {
        u0 = 0.0f; v0 = 0.0f;
        u1 = 1.0f; v1 = 1.0f;
    }

    EmitTexturedTriangle(dstX, dstY, u0, v0,
                         dstX + dstW, dstY, u1, v0,
                         dstX + dstW, dstY + dstH, u1, v1);
    EmitTexturedTriangle(dstX, dstY, u0, v0,
                         dstX + dstW, dstY + dstH, u1, v1,
                         dstX, dstY + dstH, u0, v1);

    End();

    if (rotationDeg != 0.0f)
    {
        PopMatrix();
    }
}

// ---------------------------------------------------------------------------
// Batch flushing and rendering
// ---------------------------------------------------------------------------

void BatchRenderer::DrawRenderBatch()
{
    FlushBatch();
}

void BatchRenderer::BeginFrame()
{
    if (mConfig.enableProfiling)
    {
        mFrameStartTime = clock();
    }
}

void BatchRenderer::EndFrame()
{
    clock_t start = clock();

    // Flush any pending data
    if (mInBeginEnd)
    {
        End();
    }

    if (!mVertices.empty())
    {
        FlushBatch();
    }

    clock_t end = clock();

    if (mConfig.enableProfiling)
    {
        mStats.renderTime = (double)(end - start) / CLOCKS_PER_SEC * 1000.0;
        mStats.totalTime = (double)(end - mFrameStartTime) / CLOCKS_PER_SEC * 1000.0;
        mStats.frameCount++;
        mStats.batchTime = mStats.totalTime - mStats.renderTime;
    }
}

// ---------------------------------------------------------------------------
// Statistics
// ---------------------------------------------------------------------------

void BatchRenderer::ResetStats()
{
    memset(&mStats, 0, sizeof(mStats));
}

void BatchRenderer::PrintStats() const
{
    const Stats& s = mStats;

    printf("=== BatchRenderer Stats ===\n");
    printf("  Draw Calls:        %zu\n", s.drawCalls);
    printf("  Vertices Drawn:    %zu\n", s.verticesDrawn);
    printf("  Indices Drawn:     %zu\n", s.indicesDrawn);
    printf("  Texture Switches:  %zu\n", s.textureSwitches);
    printf("  Batches Flushed:   %zu\n", s.batchesFlushed);
    printf("  Frame Count:       %zu\n", s.frameCount);
    printf("  Batch Time:        %.2f ms\n", s.batchTime);
    printf("  Render Time:       %.2f ms\n", s.renderTime);
    printf("  Total Time:        %.2f ms\n", s.totalTime);
    printf("  FPS:               %.2f\n", s.totalTime > 0.0 ? 1000.0 / s.totalTime : 0.0);
    printf("===========================\n");
}

// ---------------------------------------------------------------------------
// Projection matrix
// ---------------------------------------------------------------------------

void BatchRenderer::SetProjection(const Mat4& matrix)
{
    mProjection = matrix;
}

// ---------------------------------------------------------------------------
// Color utilities
// ---------------------------------------------------------------------------

unsigned int BatchRenderer::PackColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    return (unsigned int)r |
           ((unsigned int)g << 8) |
           ((unsigned int)b << 16) |
           ((unsigned int)a << 24);
}

void BatchRenderer::UnpackColor(unsigned int packed, unsigned char& r, unsigned char& g,
                                unsigned char& b, unsigned char& a)
{
    r = packed & 0xFF;
    g = (packed >> 8) & 0xFF;
    b = (packed >> 16) & 0xFF;
    a = (packed >> 24) & 0xFF;
}

// ---------------------------------------------------------------------------
// Internal methods
// ---------------------------------------------------------------------------

void BatchRenderer::UpdateProjection()
{
    mProjection = Mat4::Ortho(0.0f, (float)mWindowWidth,
                (float)mWindowHeight, 0.0f, -1.0f, 1.0f);
}

void BatchRenderer::FlushBatch()
{
    if (mVertices.empty() || mDrawCalls.empty())
        return;

    clock_t start = clock();

    // Bind our VAO first so index-buffer uploads (routed through the state
    // cache) target this VAO's element binding, not whatever VAO was last used.
    mStateCache->bindGLVertexArray(mVAO);

    // Upload vertex data via HardwareBuffer (lock → memcpy → unlock = uploadToGPU)
    size_t vertexBufferSize = mVertices.size() * sizeof(Vertex);
    mVBO->lock();
    memcpy(mVBO->getDataPtr(), mVertices.data(), vertexBufferSize);
    mVBO->unlock();

    // Generate indices for quads
    mIndices.clear();
    size_t vertexOffset = 0;

    for (size_t i = 0; i < mDrawCalls.size(); ++i)
    {
        const DrawCall& call = mDrawCalls[i];

        if (call.mode == MODE_QUADS)
        {
            size_t quadCount = call.vertexCount / 4;
            for (size_t q = 0; q < quadCount; ++q)
            {
                size_t baseVertex = call.vertexAlignment + q * 4;
                mIndices.push_back(static_cast<unsigned short>(baseVertex + 0));
                mIndices.push_back(static_cast<unsigned short>(baseVertex + 1));
                mIndices.push_back(static_cast<unsigned short>(baseVertex + 2));
                mIndices.push_back(static_cast<unsigned short>(baseVertex + 0));
                mIndices.push_back(static_cast<unsigned short>(baseVertex + 2));
                mIndices.push_back(static_cast<unsigned short>(baseVertex + 3));
            }
            vertexOffset += call.vertexCount;
        }
        else
        {
            vertexOffset += call.vertexCount;
        }
    }

    // Upload indices via HardwareIndexBuffer
    if (!mIndices.empty())
    {
        size_t indexBufferSize = mIndices.size() * sizeof(unsigned short);
        mIBO->lock();
        memcpy(mIBO->getDataPtr(), mIndices.data(), indexBufferSize);
        mIBO->unlock();
    }

    // Draw all draw calls
    ApplyDrawCalls();

    clock_t end = clock();

    if (mConfig.enableProfiling)
    {
        mStats.drawCalls += mDrawCalls.size();
        mStats.verticesDrawn += mVertices.size();
        mStats.indicesDrawn += mIndices.size();
        mStats.batchesFlushed++;
    }

    // Clear for next frame
    mVertices.clear();
    mIndices.clear();
    mDrawCalls.clear();
}

void BatchRenderer::ApplyDrawCalls()
{
    // Bind shader and set uniforms
    mStateCache->useGLProgram(mProgram->getProgramHandle());
    mProgram->setUniformMat4(mMvpLoc, mProjection.x);

    // Bind VAO via state cache (keeps cache aligned; avoids leaking
    // the batch VAO into the 3D render path)
    mStateCache->bindGLVertexArray(mVAO);

    size_t vertexOffset = 0;

    for (size_t i = 0; i < mDrawCalls.size(); ++i)
    {
        const DrawCall& call = mDrawCalls[i];

        // Swap GL state per draw call — each call carries the state that was
        // active when it was created, so mixed 2D/3D flags in one flush are
        // applied correctly instead of using whatever is current at flush time.
        mStateCache->setDepthTest(call.depthTest);
        mStateCache->setDepthMask(call.depthWrite);
        mStateCache->setCullFace(call.cullFace);
        mStateCache->setBlend(call.blend);
        if (call.blend)
            mStateCache->setBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        // Bind texture via state cache
        GLuint tex = (call.textureId != 0) ? call.textureId : mWhiteTexture;
        mStateCache->bindGLTexture(GL_TEXTURE_2D, 0, tex);

        // Draw
        GLenum prim = GL_TRIANGLES;
        int indexOffset = 0;

        if (call.mode == MODE_LINES)
        {
            prim = GL_LINES;
            glDrawArrays(prim, (GLint)vertexOffset, (GLsizei)call.vertexCount);
        }
        else if (call.mode == MODE_TRIANGLES)
        {
            prim = GL_TRIANGLES;
            glDrawArrays(prim, (GLint)vertexOffset, (GLsizei)call.vertexCount);
        }
        else if (call.mode == MODE_QUADS)
        {
            prim = GL_TRIANGLES;

            // Find index offset for this draw call
            for (size_t j = 0; j < i; ++j)
            {
                if (mDrawCalls[j].mode == MODE_QUADS)
                {
                    indexOffset += (mDrawCalls[j].vertexCount / 4) * 6;
                }
            }

            size_t indexCount = (call.vertexCount / 4) * 6;
            glDrawElements(prim, (GLsizei)indexCount, GL_UNSIGNED_SHORT, (void*)(size_t)(indexOffset * sizeof(unsigned short)));
        }

        vertexOffset += call.vertexCount;
    }
}

void BatchRenderer::SetupShaders()
{
    GpuProgramManager& mgr = GpuProgramManager::getSingleton();

    GpuProgram* vs = mgr.createProgram("batch_vs", VERTEX_SHADER_SOURCE, GpuProgram::VERTEX_PROGRAM);
    GpuProgram* fs = mgr.createProgram("batch_fs", FRAGMENT_SHADER_SOURCE, GpuProgram::FRAGMENT_PROGRAM);

    if (!vs || !fs)
    {
        printf("Failed to create batch shader programs\n");
        return;
    }

    mProgram = mgr.linkProgram(vs, fs);
    if (!mProgram)
    {
        printf("Failed to link batch shader\n");
        return;
    }

    mMvpLoc = mProgram->getUniformLocation("u_mvp");
    mTexLoc = mProgram->getUniformLocation("u_texture");
    mProgram->bind();
    glUniform1i(mTexLoc, 0);
    mStateCache->useGLProgram(0);
}

void BatchRenderer::SetupBuffers()
{
    // Create VBO (stream draw = dynamic, re-upload each frame)
    size_t vertexBufferSize = mConfig.maxVertices * sizeof(Vertex);
    mVBO = new HardwareVertexBuffer(sizeof(Vertex), mConfig.maxVertices, HBU_STREAM);

    // Create IBO
    size_t indexBufferSize = mConfig.maxVertices * 3 * sizeof(unsigned short);
    mIBO = new HardwareIndexBuffer(HardwareIndexBuffer::IT_16BIT,
                                    mConfig.maxVertices * 3, HBU_STREAM);

    // Create VAO and set up vertex attributes
    glGenVertexArrays(1, &mVAO);
    mStateCache->bindGLVertexArray(mVAO);
    mVBO->bind();

    GLsizei stride = sizeof(Vertex);
    // location 0: a_position (vec3)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);
    // location 1: a_texcoord (vec2)
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (void*)offsetof(Vertex, u));
    glEnableVertexAttribArray(1);
    // location 2: a_color (vec4, ubyte normalized)
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, (void*)offsetof(Vertex, r));
    glEnableVertexAttribArray(2);

    mIBO->bind();
    mStateCache->bindGLVertexArray(0);
}

void BatchRenderer::SetupTexture()
{
    unsigned char whitePixel[4] = {255, 255, 255, 255};
    glGenTextures(1, &mWhiteTexture);
    mStateCache->bindGLTexture(GL_TEXTURE_2D, 0, mWhiteTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, whitePixel);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

void BatchRenderer::SetupFontTexture()
{
    // Generate white RGBA font atlas from embedded 8x8 bitmap font
    u8* atlas = new u8[FONT_ATLAS_W * FONT_ATLAS_H * 4];
    memset(atlas, 0, FONT_ATLAS_W * FONT_ATLAS_H * 4);

    for (int g = 0; g < 96; ++g)
    {
        int cellX = (g % FONT_COLS) * 8;
        int cellY = (g / FONT_COLS) * 8;
        for (int row = 0; row < 8; ++row)
        {
            u8 bits = kFont8x8[g][row];
            for (int col = 0; col < 8; ++col)
            {
                if (!((bits >> col) & 1)) continue; // LSB = leftmost pixel
                u8* p = &atlas[((cellY + row) * FONT_ATLAS_W + cellX + col) * 4];
                p[0] = p[1] = p[2] = p[3] = 255;
            }
        }
    }

    glGenTextures(1, &mFontTexture);
    mStateCache->bindGLTexture(GL_TEXTURE_2D, 0, mFontTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, FONT_ATLAS_W, FONT_ATLAS_H, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, atlas);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    delete[] atlas;
}

void BatchRenderer::SubmitVertex(float x, float y, float z)
{
    SubmitVertex(x, y, z, mCurrentTexcoord[0], mCurrentTexcoord[1]);
}

void BatchRenderer::SubmitVertex(float x, float y, float z, float u, float v)
{
    Vertex vert;
    vert.x = x; vert.y = y; vert.z = z;
    vert.u = u;
    vert.v = v;
    UnpackColor(mCurrentColor, vert.r, vert.g, vert.b, vert.a);
    mVertices.push_back(vert);
}

void BatchRenderer::ApplyTransform(float& x, float& y, float& z)
{
    // Transform (x,y,z,1) by mCurrentMatrix
    float tx = mCurrentMatrix.x[0] * x + mCurrentMatrix.x[4] * y + mCurrentMatrix.x[8]  * z + mCurrentMatrix.x[12];
    float ty = mCurrentMatrix.x[1] * x + mCurrentMatrix.x[5] * y + mCurrentMatrix.x[9]  * z + mCurrentMatrix.x[13];
    float tz = mCurrentMatrix.x[2] * x + mCurrentMatrix.x[6] * y + mCurrentMatrix.x[10] * z + mCurrentMatrix.x[14];
    x = tx; y = ty; z = tz;
}

// ---------------------------------------------------------------------------
// Text rendering with embedded 8x8 font
// ---------------------------------------------------------------------------

void BatchRenderer::DrawText(f32 x, f32 y, f32 size, const char* text)
{
    if (!text || size <= 0.f) return;

    SetTextureId(mFontTexture);
    Begin(MODE_TRIANGLES);

    const f32 cw = 8.f / (f32)FONT_ATLAS_W;
    const f32 ch = 8.f / (f32)FONT_ATLAS_H;
    f32 penX = x, penY = y;

    for (const char* c = text; *c; ++c)
    {
        if (*c == '\n')
        {
            penX = x;
            penY += size;
            continue;
        }
        u8 code = (u8)*c;
        if (code < 32 || code > 127) code = '?';
        if (code != ' ')
        {
            int g = code - 32;
            const f32 u0 = (f32)(g % FONT_COLS) * cw;
            const f32 v0 = (f32)(g / FONT_COLS) * ch;
            const f32 u1 = u0 + cw;
            const f32 v1 = v0 + ch;

            EmitTexturedTriangle(penX, penY, u0, v0,
                                 penX + size, penY, u1, v0,
                                 penX, penY + size, u0, v1);
            EmitTexturedTriangle(penX + size, penY, u1, v0,
                                 penX + size, penY + size, u1, v1,
                                 penX, penY + size, u0, v1);
        }
        penX += size;
    }

    End();
}

f32 BatchRenderer::TextWidth(f32 size, const char* text) const
{
    if (!text) return 0.f;
    u32 longest = 0, line = 0;
    for (const char* c = text; *c; ++c)
    {
        if (*c == '\n')
        {
            if (line > longest) longest = line;
            line = 0;
            continue;
        }
        ++line;
    }
    if (line > longest) longest = line;
    return (f32)longest * size;
}

} // namespace Aurora