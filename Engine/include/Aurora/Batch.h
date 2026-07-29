  
#ifndef __Aurora_Batch_H__
#define __Aurora_Batch_H__

#include "Aurora/OpenGL.h"
#include "Aurora/Math.h"
#include "Aurora/HardwareBuffer.h"
#include "Aurora/GpuProgram.h"
#include <vector>
#include <string>

namespace Aurora
{

class GLStateCacheManager;

class BatchRenderer
{
public:
    struct Config
    {
        size_t maxVertices;
        size_t maxDrawCalls;
        size_t stackDepth;

        Config()
            : maxVertices(32768)
            , maxDrawCalls(256)
            , stackDepth(32)
        {}
    };
 

    enum BlendMode
    {
        BLEND_ALPHA = 0,
        BLEND_ADDITIVE,
        BLEND_MULTIPLIED
    };

    BatchRenderer();
    ~BatchRenderer();

    bool initialize(const Config& config = Config());
    void shutdown();

    void resize(int width, int height);

    // Transform stack
    void pushMatrix();
    void popMatrix();
    void loadIdentity();
    void translate(float x, float y, float z = 0.0f);
    void rotate(float angleDeg, float axisX, float axisY, float axisZ);
    void scale(float x, float y, float z = 1.0f);

    // State
    void setColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255);
    void setColor(float r, float g, float b, float a = 1.0f);
    void setTextureId(unsigned int textureId);
    void setBlendMode(BlendMode mode);
    void setTexcoord(float u, float v);

    // Immediate mode
    void begin(int mode);
    void end();
    void vertex2(float x, float y);
    void vertex3(float x, float y, float z);

    // Primitivas
    void drawLine(float x0, float y0, float x1, float y1);
    void drawTriangle(float x1, float y1, float x2, float y2, float x3, float y3);
    void drawRect(float x, float y, float width, float height, bool fill = true);
    void drawCircle(float cx, float cy, float radius, int segments = 32);
    void drawPolyline(const float* xyPairs, int pointCount);

    // Textura
    void drawTexture(unsigned int textureId,
                     float dstX, float dstY, float dstW, float dstH,
                     float srcX = 0.0f, float srcY = 0.0f, float srcW = 0.0f, float srcH = 0.0f,
                     float pivotX = 0.0f, float pivotY = 0.0f, float rotationDeg = 0.0f);


    void drawQuad(const Texture& tex, f32 x, f32 y, f32 w, f32 h, bool flipX = false, bool flipY = false);
    void Quad(const Texture& tex, f32 srcX, f32 srcY, f32 srcW, f32 srcH, f32 x, f32 y, f32 w, f32 h,
              bool flipX = false, bool flipY = false);

    // text with the embedded 8x8 font (ASCII 32..127, '\n' supported);
    // size = glyph height in world/pixel units, uses the current color
    void drawText(f32 x, f32 y, f32 size, const char* text);
    f32 textWidth(f32 size, const char* text) const;                     

    // Flush
    void flush();
    void beginFrame();
    void endFrame();

    // Projection
    void setProjection(const Mat4& proj);
    const Mat4& getProjection() const { return mProjection; }
 

private:
    #pragma pack(push, 1)
    struct Vertex
    {
        float x, y, z;
        float u, v;
        unsigned char r, g, b, a;
    };
    #pragma pack(pop)

    struct DrawCall
    {
        int mode;
        int vertexCount;
        size_t vertexAlignment;
        unsigned int textureId;
    };

    void setupShaders();
    void setupBuffers();
    void setupTexture();
    void applyTransform(float& x, float& y, float& z);

    static const int MODE_LINES = 0x0001;
    static const int MODE_TRIANGLES = 0x0004;
    static const int MODE_QUADS = 0x0007;

    Config mConfig;
 

    std::vector<Vertex> mVertices;
    std::vector<unsigned short> mIndices;
    std::vector<DrawCall> mDrawCalls;

    // Transform stack
    std::vector<Mat4> mMatrixStack;
    Mat4 mCurrentMatrix;

    // State
    unsigned int mCurrentColor;
    unsigned int mCurrentTextureId;
    float mCurrentTexcoord[2];
    int mCurrentMode;
    bool mInBeginEnd;
    BlendMode mCurrentBlendMode;

    // Window / projection
    int mWindowWidth;
    int mWindowHeight;
    Mat4 mProjection;

    // GL resources
    GLuint mVAO;
    HardwareVertexBuffer* mVBO;
    HardwareIndexBuffer* mIBO;
    LinkedProgram* mProgram;
    GLuint mWhiteTexture;
    GLint mLocMVP;
    GLint mLocTexture;

    GLStateCacheManager* mStateCache;
};

} // namespace Aurora

#endif

/*

tetx
    // expand the embedded 1-bit font into a white RGBA atlas (alpha = glyph)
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
    font.Load2D(atlas, FONT_ATLAS_W, FONT_ATLAS_H, TextureFormat::RGBA8);
    font.SetFilter(TextureFilter::NEAREST, TextureFilter::NEAREST);
    delete[] atlas;


void Batch::Text(f32 x, f32 y, f32 size, const char* text)
{
    if (!text || size <= 0.f) return;

    SetTexture(&font);
    SetMode(RenderPrimitive::TRIANGLES);

    const f32 cw = 8.f / (f32)FONT_ATLAS_W; // glyph cell size in UV space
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

            Vertex* v;
            u16* idx;
            u32 base;
            if (!reserve(4, 6, v, idx, base)) return;
            v[0] = {penX, penY, 0.f, u0, v0, curColor};
            v[1] = {penX, penY + size, 0.f, u0, v1, curColor};
            v[2] = {penX + size, penY + size, 0.f, u1, v1, curColor};
            v[3] = {penX + size, penY, 0.f, u1, v0, curColor};
            quadIndices(idx, base);
            applyTransform(v, 4);
        }
        penX += size; // monospace: the 8x8 glyphs include their own spacing
    }
}

f32 Batch::TextWidth(f32 size, const char* text) const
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
*/
 

class BatchRenderer
{
public:
    // Configuration based on rlgl defaults
    struct Config
    {
        size_t maxVertices;          // RL_DEFAULT_BATCH_BUFFER_ELEMENTS (8192 quads = 32768 vertices)
        size_t maxDrawCalls;         // RL_DEFAULT_BATCH_DRAWCALLS (256)
        size_t stackDepth;           // RL_MAX_MATRIX_STACK_SIZE (32)
        bool enableProfiling;        // Track performance metrics

        Config()
            : maxVertices(32768)     // 8192 quads * 4 vertices
            , maxDrawCalls(256)
            , stackDepth(32)
            , enableProfiling(true)
        {}
    };

    // Performance statistics
    struct Stats
    {
        size_t drawCalls;
        size_t verticesDrawn;
        size_t indicesDrawn;
        size_t textureSwitches;
        double batchTime;      // Time accumulating vertices (ms)
        double renderTime;     // Time uploading and drawing (ms)
        double totalTime;      // Total frame time (ms)
        size_t batchesFlushed;
        size_t frameCount;
    };

    // Blend modes (from rlgl)
    enum BlendMode
    {
        BLEND_ALPHA = 0,
        BLEND_ADDITIVE,
        BLEND_MULTIPLIED,
        BLEND_ADD_COLORS,
        BLEND_SUBTRACT_COLORS,
        BLEND_CUSTOM
    };

    BatchRenderer();
    ~BatchRenderer();

    // Initialize renderer with config
    bool Init(const Config& config = Config());
    void Shutdown();

    // Window management
    bool Resize(int width, int height);
    void GetWindowSize(int& width, int& height) const;

    // Transform stack (like rlgl)
    void PushMatrix();
    void PopMatrix();
    void LoadIdentity();
    void Translate(float x, float y, float z = 0.0f);
    void Rotate(float angleDeg, float axisX, float axisY, float axisZ);
    void Scale(float x, float y, float z = 1.0f);

    // State management
    void SetColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255);
    void SetColor(float r, float g, float b, float a = 1.0f);
    void SetTextureId(unsigned int textureId);
    void SetBlendMode(BlendMode mode);
    void SetTexcoord(float u, float v);

    // Immediate mode vertex submission (like rlgl)
    void Vertex2(float x, float y);
    void Vertex3(float x, float y, float z);

    // Drawing primitives (immediate mode style)
    void Begin(int mode);  // RL_LINES, RL_TRIANGLES, RL_QUADS
    void End();

    // Convenience functions
    void DrawLine(float x0, float y0, float x1, float y1);
    void DrawTriangle(float x1, float y1, float x2, float y2, float x3, float y3);
    void DrawRect(float x, float y, float width, float height, bool fill = true);
    void DrawQuad(float x, float y, float width, float height);
    void DrawCircle(float cx, float cy, float radius, int segments = 32);
    void DrawPolyline(const float* xyPairs, int pointCount);

    // Textured quad (srcRect = nullptr for full texture)
    void DrawTexture(unsigned int textureId,
                     float dstX, float dstY, float dstW, float dstH,
                     float srcX = 0.0f, float srcY = 0.0f, float srcW = 0.0f, float srcH = 0.0f,
                     float pivotX = 0.0f, float pivotY = 0.0f, float rotationDeg = 0.0f);

    // Force flush of current batch
    void DrawRenderBatch();

 
 
 

    // Projection matrix
    void SetProjection(const float* matrix4x4);

  

    // Color utilities
    static unsigned int PackColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a);
    static void UnpackColor(unsigned int packed, unsigned char& r, unsigned char& g,
                            unsigned char& b, unsigned char& a);
 

private:
    // Vertex structure (32 bytes with world position for lighting)
    struct Vertex
    {
        float x, y, z;           // Position (transformed) — 12 bytes
        float u, v;             // Texcoord — 8 bytes
        unsigned char r, g, b, a; // Color — 4 bytes
    
    };

    // Draw call (from rlgl)
    struct DrawCall
    {
        int mode;               // LINES, TRIANGLES, QUADS
        int vertexCount;        // Number of vertices
        int vertexAlignment;    // For index alignment
        unsigned int textureId; // Texture for this draw
    };

    // Internal methods
    void UpdateProjection();
    void FlushBatch();
    void ApplyDrawCalls();
    void SetupShaders();
    void SetupBuffers();
    void SetupTexture();

    // Vertex operations
    void SubmitVertex(float x, float y, float z);
    void ApplyTransform(float& x, float& y, float& z);

    // Matrix operations (column-major, like OpenGL)
    void MatrixIdentity(float* mat);
    void MatrixMultiply(const float* left, const float* right, float* result);
    void MatrixTranslate(float* mat, float x, float y, float z);
    void MatrixRotate(float* mat, float angle, float x, float y, float z);
    void MatrixScale(float* mat, float x, float y, float z);
    void MatrixOrtho(float* mat, float left, float right, float bottom, float top, float near, float far);

    // Configuration
    Config m_config;

 

    // Vertex data (CPU side)
    std::vector<Vertex> m_vertices;
    std::vector<unsigned short> m_indices;

    // Draw calls
    std::vector<DrawCall> m_drawCalls;

    // Transform stack
    std::vector<std::vector<float>> m_matrixStack;
    std::vector<float> m_currentMatrix;
    int m_stackTop;

    // Current state
    unsigned int m_currentColor;
    unsigned int m_currentTextureId;
    float m_currentTexcoord[2];
    int m_currentMode;
    bool m_inBeginEnd;

    // Blend mode
    BlendMode m_currentBlendMode;
 

    // Window size
    int m_windowWidth;
    int m_windowHeight;
    float m_projection[16];

    // Shader locations
    int m_mvpLoc;
    int m_textureLoc;
    int m_worldPosLoc;         // Vertex attrib location for world pos
    int m_ambientColorLoc;
    int m_ambientIntensityLoc;
    int m_lightCountLoc;
    int m_lightingEnabledLoc;

 

    // Constants
    static const int MODE_LINES = 0x0001;
    static const int MODE_TRIANGLES = 0x0004;
    static const int MODE_QUADS = 0x0007;
};

 