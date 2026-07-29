#include "Bathc.h"
 
#include <algorithm>
#include <cstring>
#include <cstdio>

namespace batch2d
{

static const float PI = 3.14159265359f;
static const float DEG2RAD = PI / 180.0f;

// Shader source (GLSL 330)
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
 
 
// ---------------------------------------------------------------------------
// Constructor / Destructor
// ---------------------------------------------------------------------------

BatchRenderer::BatchRenderer()
    : m_currentColor(0xFFFFFFFF)
    , m_currentTextureId(0)
    , m_currentMode(MODE_TRIANGLES)
    , m_inBeginEnd(false)
    , m_currentBlendMode(BLEND_ALPHA)
    , m_stackTop(0)
    , m_windowWidth(800)
    , m_windowHeight(600)
    , m_mvpLoc(-1)
    , m_textureLoc(-1)
    , m_worldPosLoc(-1)
    , m_ambientColorLoc(-1)
    , m_ambientIntensityLoc(-1)
    , m_lightCountLoc(-1)
    , m_lightingEnabledLoc(-1)
    , m_lightSystem(nullptr)
    , m_lightingEnabled(false)
{
    memset(&m_stats, 0, sizeof(m_stats));
    memset(m_currentTexcoord, 0, sizeof(m_currentTexcoord));
    memset(m_projection, 0, sizeof(m_projection));
    memset(m_lightUboData, 0, sizeof(m_lightUboData));
    m_currentMatrix.resize(16);
    MatrixIdentity(m_currentMatrix.data());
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
    m_config = config;

    // Reserve capacity for vertex data
    m_vertices.reserve(m_config.maxVertices);
    m_indices.reserve(m_config.maxVertices * 2); // Rough estimate
    m_drawCalls.reserve(m_config.maxDrawCalls);

    // Reserve matrix stack
    m_matrixStack.reserve(m_config.stackDepth);

    // Setup OpenGL objects
    SetupShaders();
    SetupBuffers();
    SetupTexture();

    // Setup default state
    gl::Renderer::SetBlend(true);
    gl::Renderer::SetBlendFactors(gl::BlendFactor::SRC_ALPHA, gl::BlendFactor::ONE_MINUS_SRC_ALPHA);
    gl::Renderer::SetDepthTest(false);
    gl::Renderer::SetCull(gl::CullMode::NONE);

    // Ensure culling and depth are disabled at GL level too
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Setup projection
    UpdateProjection();

    ResetStats();

    printf("BatchRenderer initialized: maxVertices=%zu, maxDrawCalls=%zu\n",
           m_config.maxVertices, m_config.maxDrawCalls);

    return true;
}

void BatchRenderer::Shutdown()
{
    m_shader.Release();
    m_vbo.Release();
    m_ibo.Release();
    m_lightUbo.Release();
    m_vao.Release();
    m_whiteTexture.Release();

    m_vertices.clear();
    m_indices.clear();
    m_drawCalls.clear();
    m_matrixStack.clear();
}

// ---------------------------------------------------------------------------
// Window management
// ---------------------------------------------------------------------------

bool BatchRenderer::Resize(int width, int height)
{
    if (width <= 0 || height <= 0)
        return false;

    m_windowWidth = width;
    m_windowHeight = height;
    UpdateProjection();
    gl::Renderer::Viewport(0, 0, width, height);
    return true;
}

void BatchRenderer::GetWindowSize(int& width, int& height) const
{
    width = m_windowWidth;
    height = m_windowHeight;
}

// ---------------------------------------------------------------------------
// Transform stack (like rlgl)
// ---------------------------------------------------------------------------

void BatchRenderer::PushMatrix()
{
    if (m_stackTop < (int)m_config.stackDepth)
    {
        m_matrixStack.push_back(m_currentMatrix);
        m_stackTop++;
    }
}

void BatchRenderer::PopMatrix()
{
    if (m_stackTop > 0)
    {
        m_currentMatrix = m_matrixStack.back();
        m_matrixStack.pop_back();
        m_stackTop--;
    }
    else
    {
        MatrixIdentity(m_currentMatrix.data());
    }
}

void BatchRenderer::LoadIdentity()
{
    MatrixIdentity(m_currentMatrix.data());
}

void BatchRenderer::Translate(float x, float y, float z)
{
    MatrixTranslate(m_currentMatrix.data(), x, y, z);
}

void BatchRenderer::Rotate(float angleDeg, float axisX, float axisY, float axisZ)
{
    MatrixRotate(m_currentMatrix.data(), angleDeg, axisX, axisY, axisZ);
}

void BatchRenderer::Scale(float x, float y, float z)
{
    MatrixScale(m_currentMatrix.data(), x, y, z);
}

// ---------------------------------------------------------------------------
// State management
// ---------------------------------------------------------------------------

void BatchRenderer::SetColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    m_currentColor = PackColor(r, g, b, a);
}

void BatchRenderer::SetColor(float r, float g, float b, float a)
{
    m_currentColor = PackColor(
        static_cast<unsigned char>(r * 255.0f + 0.5f),
        static_cast<unsigned char>(g * 255.0f + 0.5f),
        static_cast<unsigned char>(b * 255.0f + 0.5f),
        static_cast<unsigned char>(a * 255.0f + 0.5f)
    );
}

void BatchRenderer::SetTextureId(unsigned int textureId)
{
    if (m_currentTextureId != textureId)
    {
        m_currentTextureId = textureId;
        if (m_config.enableProfiling)
        {
            m_stats.textureSwitches++;
        }
    }
}

void BatchRenderer::SetBlendMode(BlendMode mode)
{
    if (m_currentBlendMode != mode)
    {
        m_currentBlendMode = mode;

        switch (mode)
        {
            case BLEND_ALPHA:
                gl::Renderer::SetBlendFactors(gl::BlendFactor::SRC_ALPHA, gl::BlendFactor::ONE_MINUS_SRC_ALPHA);
                break;
            case BLEND_ADDITIVE:
                gl::Renderer::SetBlendFactors(gl::BlendFactor::SRC_ALPHA, gl::BlendFactor::ONE);
                break;
            case BLEND_MULTIPLIED:
                gl::Renderer::SetBlendFactors(gl::BlendFactor::DST_COLOR, gl::BlendFactor::ZERO);
                break;
            case BLEND_ADD_COLORS:
                gl::Renderer::SetBlendFactors(gl::BlendFactor::SRC_COLOR, gl::BlendFactor::DST_COLOR);
                break;
            case BLEND_SUBTRACT_COLORS:
                gl::Renderer::SetBlendFactors(gl::BlendFactor::SRC_COLOR, gl::BlendFactor::ONE_MINUS_DST_COLOR);
                break;
            default:
                break;
        }
    }
}

void BatchRenderer::SetTexcoord(float u, float v)
{
    m_currentTexcoord[0] = u;
    m_currentTexcoord[1] = v;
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
    if (!m_inBeginEnd)
        return;

    // Apply current transform (produces world-space coordinates in VBO)
    ApplyTransform(x, y, z);

    // World position = post-transform coordinates (same space as lights)
    float wx = x, wy = y;

    // Add vertex
    Vertex v;
    v.x = x; v.y = y; v.z = z;
    v.u = m_currentTexcoord[0];
    v.v = m_currentTexcoord[1];
    UnpackColor(m_currentColor, v.r, v.g, v.b, v.a);
    v.wx = wx;
    v.wy = wy;

    m_vertices.push_back(v);

    // Check capacity and flush if needed
    if (m_vertices.size() >= m_config.maxVertices)
    {
        FlushBatch();
    }
}

// ---------------------------------------------------------------------------
// Drawing primitives (immediate mode style)
// ---------------------------------------------------------------------------

void BatchRenderer::Begin(int mode)
{
    if (m_inBeginEnd)
    {
        printf("Warning: BatchRenderer::Begin() called without End()\n");
        End();
    }

    m_inBeginEnd = true;
    m_currentMode = mode;

    // Start new draw call
    if (m_drawCalls.empty() ||
        m_drawCalls.back().mode != mode ||
        m_drawCalls.back().textureId != m_currentTextureId)
    {
        DrawCall call;
        call.mode = mode;
        call.vertexCount = 0;
        call.vertexAlignment = 0;
        call.textureId = m_currentTextureId;
        m_drawCalls.push_back(call);
    }
}

void BatchRenderer::End()
{
    if (!m_inBeginEnd)
        return;

    m_inBeginEnd = false;

    // Update current draw call vertex count
    if (!m_drawCalls.empty())
    {
        m_drawCalls.back().vertexCount = m_vertices.size() - m_drawCalls.back().vertexAlignment;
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
    if (m_config.enableProfiling)
    {
        m_frameStartTime = clock();
    }
}

void BatchRenderer::EndFrame()
{
    clock_t start = clock();

    // Flush any pending data
    if (m_inBeginEnd)
    {
        End();
    }

    if (!m_vertices.empty())
    {
        FlushBatch();
    }

    clock_t end = clock();

    if (m_config.enableProfiling)
    {
        m_stats.renderTime = (double)(end - start) / CLOCKS_PER_SEC * 1000.0;
        m_stats.totalTime = (double)(end - m_frameStartTime) / CLOCKS_PER_SEC * 1000.0;
        m_stats.frameCount++;
        m_stats.batchTime = m_stats.totalTime - m_stats.renderTime;
    }
}

// ---------------------------------------------------------------------------
// Statistics
// ---------------------------------------------------------------------------

void BatchRenderer::ResetStats()
{
    memset(&m_stats, 0, sizeof(m_stats));
}

void BatchRenderer::PrintStats() const
{
    const Stats& s = m_stats;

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

void BatchRenderer::SetProjection(const float* matrix4x4)
{
    if (matrix4x4)
    {
        memcpy(m_projection, matrix4x4, sizeof(m_projection));
    }
}

// ---------------------------------------------------------------------------
// Lighting system
// ---------------------------------------------------------------------------

void BatchRenderer::SetLightSystem(LightSystem* lights)
{
    m_lightSystem = lights;
}

void BatchRenderer::EnableLighting(bool enable)
{
    m_lightingEnabled = enable;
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
    MatrixOrtho(m_projection, 0.0f, (float)m_windowWidth,
                (float)m_windowHeight, 0.0f, -1.0f, 1.0f);
}

void BatchRenderer::FlushBatch()
{
    if (m_vertices.empty() || m_drawCalls.empty())
        return;

    clock_t start = clock();

    // Upload vertex data (orphaning technique for better performance)
    size_t vertexBufferSize = m_vertices.size() * sizeof(Vertex);
    m_vbo.Upload(m_vertices.data(), vertexBufferSize, 0);

    // Generate indices for quads
    m_indices.clear();
    size_t vertexOffset = 0;

    for (size_t i = 0; i < m_drawCalls.size(); ++i)
    {
        const DrawCall& call = m_drawCalls[i];

        if (call.mode == MODE_QUADS)
        {
            size_t quadCount = call.vertexCount / 4;
            for (size_t q = 0; q < quadCount; ++q)
            {
                m_indices.push_back(static_cast<unsigned short>(vertexOffset + q * 4 + 0));
                m_indices.push_back(static_cast<unsigned short>(vertexOffset + q * 4 + 1));
                m_indices.push_back(static_cast<unsigned short>(vertexOffset + q * 4 + 2));
                m_indices.push_back(static_cast<unsigned short>(vertexOffset + q * 4 + 0));
                m_indices.push_back(static_cast<unsigned short>(vertexOffset + q * 4 + 2));
                m_indices.push_back(static_cast<unsigned short>(vertexOffset + q * 4 + 3));
            }
            vertexOffset += call.vertexCount;
        }
        else
        {
            vertexOffset += call.vertexCount;
        }
    }

    // Upload indices
    if (!m_indices.empty())
    {
        size_t indexBufferSize = m_indices.size() * sizeof(unsigned short);
        m_ibo.Upload(m_indices.data(), indexBufferSize, 0);
    }

    // Draw all draw calls
    ApplyDrawCalls();

    clock_t end = clock();

    if (m_config.enableProfiling)
    {
        m_stats.drawCalls += m_drawCalls.size();
        m_stats.verticesDrawn += m_vertices.size();
        m_stats.indicesDrawn += m_indices.size();
        m_stats.batchesFlushed++;
    }

    // Clear for next frame
    m_vertices.clear();
    m_indices.clear();
    m_drawCalls.clear();
}

void BatchRenderer::ApplyDrawCalls()
{
    // Bind shader and set uniforms
    m_shader.Bind();
    m_shader.SetMat4(m_mvpLoc, m_projection);

    // Upload lighting data
    if (m_lightSystem && m_lightingEnabled)
    {
        int lightCount = 0;
        m_lightSystem->PackUBO(m_lightUboData, lightCount);

        // Upload UBO
        m_lightUbo.Upload(m_lightUboData, LightSystem::MAX_LIGHTS * 4 * 4 * sizeof(float), 0);

        // Set uniforms
        float ar, ag, ab, ai;
        m_lightSystem->GetAmbient(ar, ag, ab, ai);
        m_shader.SetVec4(m_ambientColorLoc, ar, ag, ab, 1.0f);
        m_shader.SetFloat(m_ambientIntensityLoc, ai);
        m_shader.SetInt(m_lightCountLoc, lightCount);
        m_shader.SetInt(m_lightingEnabledLoc, 1);
    }
    else
    {
        m_shader.SetInt(m_lightingEnabledLoc, 0);
    }

    // Bind VAO
    m_vao.Bind();

    size_t vertexOffset = 0;

    for (size_t i = 0; i < m_drawCalls.size(); ++i)
    {
        const DrawCall& call = m_drawCalls[i];

        // Bind texture - use direct GL call for now
        // TODO: Use coregl Texture wrapper properly
        if (call.textureId != 0)
        {
            glBindTexture(GL_TEXTURE_2D, call.textureId);
        }
        else
        {
            glBindTexture(GL_TEXTURE_2D, m_whiteTexture.GetHandle());
        }

        // Set blend mode
        // (Already set by SetBlendMode, but we could optimize here)

        // Draw
        gl::RenderPrimitive prim = gl::RenderPrimitive::TRIANGLES;
        int indexOffset = 0;

        if (call.mode == MODE_LINES)
        {
            prim = gl::RenderPrimitive::LINES;
            gl::Renderer::Draw(prim, call.vertexCount, vertexOffset);
        }
        else if (call.mode == MODE_TRIANGLES)
        {
            prim = gl::RenderPrimitive::TRIANGLES;
            gl::Renderer::Draw(prim, call.vertexCount, vertexOffset);
        }
        else if (call.mode == MODE_QUADS)
        {
            prim = gl::RenderPrimitive::TRIANGLES;

            // Find index offset for this draw call
            for (size_t j = 0; j < i; ++j)
            {
                if (m_drawCalls[j].mode == MODE_QUADS)
                {
                    indexOffset += (m_drawCalls[j].vertexCount / 4) * 6;
                }
            }

            size_t indexCount = (call.vertexCount / 4) * 6;
            gl::Renderer::DrawIndexed(prim, indexCount, indexOffset);
        }

        vertexOffset += call.vertexCount;
    }

    m_vao.Unbind();
    m_shader.Unbind();
}

void BatchRenderer::SetupShaders()
{
    // Compile lighting vertex shader (has a_worldPos at location 3)
    if (!m_shader.LoadFromString(gl::PipelineStage::VERTEX, LIGHT_VERTEX_SHADER_SOURCE))
    {
        printf("Failed to compile vertex shader: %s\n", m_shader.GetLog());
        return;
    }

    // Compile lighting fragment shader
    if (!m_shader.LoadFromString(gl::PipelineStage::FRAGMENT, LIGHT_FRAGMENT_SHADER_SOURCE))
    {
        printf("Failed to compile fragment shader: %s\n", m_shader.GetLog());
        return;
    }

    if (!m_shader.Link())
    {
        printf("Failed to link shader: %s\n", m_shader.GetLog());
        return;
    }

    m_mvpLoc = m_shader.GetLocation("u_mvp");
    m_textureLoc = m_shader.GetLocation("u_texture");
    m_shader.SetInt(m_textureLoc, 0);

    // Lighting uniform locations
    m_ambientColorLoc = m_shader.GetLocation("u_ambientColor");
    m_ambientIntensityLoc = m_shader.GetLocation("u_ambientIntensity");
    m_lightCountLoc = m_shader.GetLocation("u_lightCount");
    m_lightingEnabledLoc = m_shader.GetLocation("u_lightingEnabled");

    // Bind UBO to binding point 0
    m_shader.BindUniformBlock("LightBlock", 0);
}

void BatchRenderer::SetupBuffers()
{
    // Allocate VBO
    size_t vertexBufferSize = m_config.maxVertices * sizeof(Vertex);
    m_vbo.Allocate(gl::BufferType::ARRAY, nullptr, vertexBufferSize, gl::UsageType::STREAM_DRAW);

    // Allocate IBO
    size_t indexBufferSize = m_config.maxVertices * 3 * sizeof(unsigned short);
    m_ibo.Allocate(gl::BufferType::ELEMENT_ARRAY, nullptr, indexBufferSize, gl::UsageType::STREAM_DRAW);

    // Setup VAO layout — 4 attributes
    // location 0: a_position (vec3)
    // location 1: a_texcoord (vec2)
    // location 2: a_color    (vec4, ubyte normalized)
    // location 3: a_worldPos (vec2) — for lighting
    gl::VertexAttrib attribs[4];
    attribs[0].type = gl::VertexAttribType::FLOAT;
    attribs[0].components = 3;
    attribs[0].divisor = 0;
    attribs[0].normalized = false;

    attribs[1].type = gl::VertexAttribType::FLOAT;
    attribs[1].components = 2;
    attribs[1].divisor = 0;
    attribs[1].normalized = false;

    attribs[2].type = gl::VertexAttribType::UBYTE;
    attribs[2].components = 4;
    attribs[2].divisor = 0;
    attribs[2].normalized = true;

    attribs[3].type = gl::VertexAttribType::FLOAT;
    attribs[3].components = 2;
    attribs[3].divisor = 0;
    attribs[3].normalized = false;

    m_vao.AddVertexBuffer(m_vbo, attribs, 4, sizeof(Vertex));
    m_vao.SetIndexBuffer(m_ibo, gl::VertexAttribType::USHORT);

    // Setup UBO for lights (128 lights x 4 vec4 = 8192 bytes)
    m_lightUbo.Allocate(gl::BufferType::UNIFORM, nullptr,
                        LightSystem::MAX_LIGHTS * 4 * 4 * sizeof(float),
                        gl::UsageType::DYNAMIC_DRAW);
    m_lightUbo.BindBase(0);
}

void BatchRenderer::SetupTexture()
{
    unsigned char whitePixel[4] = {255, 255, 255, 255};
    m_whiteTexture.Load2D(whitePixel, 1, 1, gl::TextureFormat::RGBA8);
}

void BatchRenderer::SubmitVertex(float x, float y, float z)
{
    Vertex v;
    v.x = x; v.y = y; v.z = z;
    v.u = m_currentTexcoord[0];
    v.v = m_currentTexcoord[1];
    UnpackColor(m_currentColor, v.r, v.g, v.b, v.a);
    v.wx = x;
    v.wy = y;
    m_vertices.push_back(v);
}

void BatchRenderer::ApplyTransform(float& x, float& y, float& z)
{
    float vec[4] = {x, y, z, 1.0f};
    float result[4];

    for (int i = 0; i < 4; ++i)
    {
        result[i] = m_currentMatrix[i] * vec[0] +
                    m_currentMatrix[i + 4] * vec[1] +
                    m_currentMatrix[i + 8] * vec[2] +
                    m_currentMatrix[i + 12] * vec[3];
    }

    x = result[0];
    y = result[1];
    z = result[2];
}

// ---------------------------------------------------------------------------
// Matrix operations (column-major, like OpenGL)
// ---------------------------------------------------------------------------

void BatchRenderer::MatrixIdentity(float* mat)
{
    memset(mat, 0, 16 * sizeof(float));
    mat[0] = mat[5] = mat[10] = mat[15] = 1.0f;
}

void BatchRenderer::MatrixMultiply(const float* left, const float* right, float* result)
{
    for (int c = 0; c < 4; ++c)
    {
        for (int r = 0; r < 4; ++r)
        {
            result[c * 4 + r] = left[r] * right[c * 4] +
                                left[4 + r] * right[c * 4 + 1] +
                                left[8 + r] * right[c * 4 + 2] +
                                left[12 + r] * right[c * 4 + 3];
        }
    }
}

void BatchRenderer::MatrixTranslate(float* mat, float x, float y, float z)
{
    mat[12] += x;
    mat[13] += y;
    mat[14] += z;
}

void BatchRenderer::MatrixRotate(float* mat, float angle, float x, float y, float z)
{
    float rad = angle * DEG2RAD;
    float c = cosf(rad);
    float s = sinf(rad);

    float len = sqrtf(x * x + y * y + z * z);
    if (len > 0.00001f)
    {
        x /= len;
        y /= len;
        z /= len;
    }

    float xx = x * x, yy = y * y, zz = z * z;
    float xy = x * y, xz = x * z, yz = y * z;
    float xs = x * s, ys = y * s, zs = z * s;

    float rot[16];
    rot[0] = (1.0f - c) * xx + c;
    rot[1] = (1.0f - c) * xy + zs;
    rot[2] = (1.0f - c) * xz - ys;
    rot[3] = 0.0f;
    rot[4] = (1.0f - c) * xy - zs;
    rot[5] = (1.0f - c) * yy + c;
    rot[6] = (1.0f - c) * yz + xs;
    rot[7] = 0.0f;
    rot[8] = (1.0f - c) * xz + ys;
    rot[9] = (1.0f - c) * yz - xs;
    rot[10] = (1.0f - c) * zz + c;
    rot[11] = 0.0f;
    rot[12] = 0.0f;
    rot[13] = 0.0f;
    rot[14] = 0.0f;
    rot[15] = 1.0f;

    float temp[16];
    memcpy(temp, mat, 16 * sizeof(float));
    MatrixMultiply(temp, rot, mat);
}

void BatchRenderer::MatrixScale(float* mat, float x, float y, float z)
{
    mat[0] *= x;
    mat[1] *= x;
    mat[2] *= x;
    mat[3] *= x;
    mat[4] *= y;
    mat[5] *= y;
    mat[6] *= y;
    mat[7] *= y;
    mat[8] *= z;
    mat[9] *= z;
    mat[10] *= z;
    mat[11] *= z;
}

void BatchRenderer::MatrixOrtho(float* mat, float left, float right, float bottom, float top, float near, float far)
{
    memset(mat, 0, 16 * sizeof(float));

    mat[0] = 2.0f / (right - left);
    mat[5] = 2.0f / (top - bottom);
    mat[10] = -2.0f / (far - near);
    mat[12] = -(right + left) / (right - left);
    mat[13] = -(top + bottom) / (top - bottom);
    mat[14] = -(far + near) / (far - near);
    mat[15] = 1.0f;
}

} // namespace batch2d