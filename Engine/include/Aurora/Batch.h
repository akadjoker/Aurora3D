#pragma once

 
#include <vector>
#include <ctime>
#include <cmath>

 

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

 