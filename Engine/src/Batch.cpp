#include "Aurora/Batch.h"
#include "Aurora/GLStateCacheManager.h"
#include "font_data.h"

#include <algorithm>
#include <cstring>
#include <cstdio>

namespace Aurora
{

// Font atlas constants
static const int FONT_COLS = 16;
static const int FONT_ATLAS_W = 128;  // 16 cols * 8px
static const int FONT_ATLAS_H = 48;   // 6 rows * 8px

static const float PI = 3.14159265359f;
static const float DEG2RAD = PI / 180.0f;

// ---------------------------------------------------------------------------
// Shader sources — desktop uses GLSL #version 330 core,
// mobile/web use GLSL ES #version 300 es.
// ---------------------------------------------------------------------------
#if defined(AURORA_GL_DESKTOP) || defined(AURORA_GL_APPLE)

static const char* VERTEX_SHADER_SOURCE = R"(
#version 330 core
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

static const char* FRAGMENT_SHADER_SOURCE = R"(
#version 330 core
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

#else // AURORA_GL_WEB || AURORA_GL_ANDROID

static const char* VERTEX_SHADER_SOURCE = R"(
#version 300 es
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

static const char* FRAGMENT_SHADER_SOURCE = R"(
#version 300 es
precision mediump float;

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

#endif
 
 
// ---------------------------------------------------------------------------
// Constructor / Destructor
// ---------------------------------------------------------------------------

BatchRenderer::BatchRenderer()
    : mCurrentColor(0xFFFFFFFF)
    , mCurrentTextureId(0)
    , mCurrentMode(MODE_TRIANGLES)
    , mInBeginEnd(false)
    , mCurrentBlendMode(BLEND_ALPHA)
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

    // Init state cache (must be before any GL setup calls)
    mStateCache = &GLStateCacheManager::getSingleton();
    mStateCache->initializeCache();

    // Setup OpenGL objects
    SetupShaders();
    SetupBuffers();
    SetupTexture();
    SetupFontTexture();

    // Setup default state
    mStateCache->setBlend(true);
    mStateCache->setBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    mStateCache->setDepthTest(false);
    mStateCache->setCullFace(false);

    // Setup projection
    UpdateProjection();

    ResetStats();

    printf("BatchRenderer initialized: maxVertices=%zu, maxDrawCalls=%zu\n",
           mConfig.maxVertices, mConfig.maxDrawCalls);

    return true;
}

void BatchRenderer::Shutdown()
{
    delete mVBO;  mVBO = nullptr;
    delete mIBO;  mIBO = nullptr;
    if (mVAO) { glDeleteVertexArrays(1, &mVAO); mVAO = 0; }
    if (mWhiteTexture) { glDeleteTextures(1, &mWhiteTexture); mWhiteTexture = 0; }
    if (mFontTexture)
    {
        glDeleteTextures(1, &mFontTexture);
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
    mCurrentMatrix = Mat4::Translate(x, y, z) * mCurrentMatrix;
}

void BatchRenderer::Rotate(float angleDeg, float axisX, float axisY, float axisZ)
{
    Vec3 axis(axisX, axisY, axisZ);
    float angleRad = angleDeg * (Pi / 180.0f);
    mCurrentMatrix = Mat4::Rotate(axis, angleRad) * mCurrentMatrix;
}

void BatchRenderer::Scale(float x, float y, float z)
{
    mCurrentMatrix = Mat4::Scale(x, y, z) * mCurrentMatrix;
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

    // Start new draw call
    if (mDrawCalls.empty() ||
        mDrawCalls.back().mode != mode ||
        mDrawCalls.back().textureId != mCurrentTextureId)
    {
        DrawCall call;
        call.mode = mode;
        call.vertexCount = 0;
        call.vertexAlignment = 0;
        call.textureId = mCurrentTextureId;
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
    Begin(MODE_LINES);
    Vertex2(x0, y0);
    Vertex2(x1, y1);
    End();
}

void BatchRenderer::DrawTriangle(float x1, float y1, float x2, float y2, float x3, float y3)
{
    Begin(MODE_TRIANGLES);
    Vertex2(x1, y1);
    Vertex2(x2, y2);
    Vertex2(x3, y3);
    End();
}

void BatchRenderer::DrawRect(float x, float y, float width, float height, bool fill)
{
    if (fill)
    {
        Begin(MODE_TRIANGLES);
        Vertex2(x, y);
        Vertex2(x + width, y);
        Vertex2(x, y + height);
        Vertex2(x + width, y);
        Vertex2(x + width, y + height);
        Vertex2(x, y + height);
        End();
    }
    else
    {
        Begin(MODE_LINES);
        Vertex2(x, y);
        Vertex2(x + width, y);
        Vertex2(x + width, y);
        Vertex2(x + width, y + height);
        Vertex2(x + width, y + height);
        Vertex2(x, y + height);
        Vertex2(x, y + height);
        Vertex2(x, y);
        End();
    }
}

void BatchRenderer::DrawQuad(float x, float y, float width, float height)
{
    Begin(MODE_QUADS);
    Vertex2(x, y);
    Vertex2(x + width, y);
    Vertex2(x + width, y + height);
    Vertex2(x, y + height);
    End();
}

void BatchRenderer::DrawCircle(float cx, float cy, float radius, int segments)
{
    Begin(MODE_LINES);
    for (int i = 0; i < segments; ++i)
    {
        float angle1 = (float)i * 2.0f * PI / (float)segments;
        float angle2 = (float)(i + 1) * 2.0f * PI / (float)segments;

        float x1 = cx + cosf(angle1) * radius;
        float y1 = cy + sinf(angle1) * radius;
        float x2 = cx + cosf(angle2) * radius;
        float y2 = cy + sinf(angle2) * radius;

        Vertex2(x1, y1);
        Vertex2(x2, y2);
    }
    End();
}

void BatchRenderer::DrawPolyline(const float* xyPairs, int pointCount)
{
    if (!xyPairs || pointCount < 2)
        return;

    Begin(MODE_LINES);
    for (int i = 0; i < pointCount - 1; ++i)
    {
        Vertex2(xyPairs[i * 2], xyPairs[i * 2 + 1]);
        Vertex2(xyPairs[(i + 1) * 2], xyPairs[(i + 1) * 2 + 1]);
    }
    End();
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

    Begin(MODE_QUADS);

    float u0 = srcX, v0 = srcY;
    float u1 = srcX + srcW, v1 = srcY + srcH;

    if (srcW == 0.0f || srcH == 0.0f)
    {
        u0 = 0.0f; v0 = 0.0f;
        u1 = 1.0f; v1 = 1.0f;
    }

    SetTexcoord(u0, v0);
    Vertex2(dstX, dstY);

    SetTexcoord(u1, v0);
    Vertex2(dstX + dstW, dstY);

    SetTexcoord(u1, v1);
    Vertex2(dstX + dstW, dstY + dstH);

    SetTexcoord(u0, v1);
    Vertex2(dstX, dstY + dstH);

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
                mIndices.push_back(static_cast<unsigned short>(vertexOffset + q * 4 + 0));
                mIndices.push_back(static_cast<unsigned short>(vertexOffset + q * 4 + 1));
                mIndices.push_back(static_cast<unsigned short>(vertexOffset + q * 4 + 2));
                mIndices.push_back(static_cast<unsigned short>(vertexOffset + q * 4 + 0));
                mIndices.push_back(static_cast<unsigned short>(vertexOffset + q * 4 + 2));
                mIndices.push_back(static_cast<unsigned short>(vertexOffset + q * 4 + 3));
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
    // Ensure 2D-friendly state before drawing
    mStateCache->setDepthTest(false);
    mStateCache->setCullFace(false);
    mStateCache->setBlend(true);
    mStateCache->setBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Bind shader and set uniforms
    mStateCache->useGLProgram(mProgram->getProgramHandle());
    mProgram->setUniformMat4(mMvpLoc, mProjection.x);

    // Bind VAO
    glBindVertexArray(mVAO);

    size_t vertexOffset = 0;

    for (size_t i = 0; i < mDrawCalls.size(); ++i)
    {
        const DrawCall& call = mDrawCalls[i];

        // Bind texture via state cache
        GLuint tex = (call.textureId != 0) ? call.textureId : mWhiteTexture;
        mStateCache->bindGLTexture(GL_TEXTURE_2D, 0, tex);

        // Set blend mode
        // (Already set by SetBlendMode, but we could optimize here)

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

    mStateCache->useGLProgram(0);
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
    glBindTexture(GL_TEXTURE_2D, mFontTexture);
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
    Vertex v;
    v.x = x; v.y = y; v.z = z;
    v.u = mCurrentTexcoord[0];
    v.v = mCurrentTexcoord[1];
    UnpackColor(mCurrentColor, v.r, v.g, v.b, v.a);
    mVertices.push_back(v);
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

void BatchRenderer::drawText(f32 x, f32 y, f32 size, const char* text)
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

            // Tri 1
            SetTexcoord(u0, v0);
            Vertex3(penX, penY, 0.f);
            SetTexcoord(u1, v0);
            Vertex3(penX + size, penY, 0.f);
            SetTexcoord(u0, v1);
            Vertex3(penX, penY + size, 0.f);

            // Tri 2
            SetTexcoord(u1, v0);
            Vertex3(penX + size, penY, 0.f);
            SetTexcoord(u1, v1);
            Vertex3(penX + size, penY + size, 0.f);
            SetTexcoord(u0, v1);
            Vertex3(penX, penY + size, 0.f);
        }
        penX += size;
    }

    End();
}

f32 BatchRenderer::textWidth(f32 size, const char* text) const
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