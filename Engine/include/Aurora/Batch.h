  
#ifndef __Aurora_Batch_H__
#define __Aurora_Batch_H__

#include "Aurora/OpenGL.h"
#include "Aurora/Math.h"
#include "Aurora/HardwareBuffer.h"
#include "Aurora/GpuProgram.h"
#include <vector>
#include <string>
#include <ctime>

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
        bool enableProfiling;

        Config()
            : maxVertices(32768)
            , maxDrawCalls(256)
            , stackDepth(32)
            , enableProfiling(true)
        {}
    };

    struct Stats
    {
        size_t drawCalls;
        size_t verticesDrawn;
        size_t indicesDrawn;
        size_t textureSwitches;
        double batchTime;
        double renderTime;
        double totalTime;
        size_t batchesFlushed;
        size_t frameCount;
    };

    enum BlendMode
    {
        BLEND_ALPHA = 0,
        BLEND_ADDITIVE,
        BLEND_MULTIPLIED,
        BLEND_ADD_COLORS,
        BLEND_SUBTRACT_COLORS
    };

    BatchRenderer();
    ~BatchRenderer();

    bool Init(const Config& config = Config());
    void Shutdown();

    bool Resize(int width, int height);
    void GetWindowSize(int& width, int& height) const;

    // Transform stack
    void PushMatrix();
    void PopMatrix();
    void LoadIdentity();
    void Translate(float x, float y, float z = 0.0f);
    void Rotate(float angleDeg, float axisX, float axisY, float axisZ);
    void Scale(float x, float y, float z = 1.0f);

    // State
    void SetColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255);
    void SetColor(float r, float g, float b, float a = 1.0f);
    void SetTextureId(unsigned int textureId);
    void SetBlendMode(BlendMode mode);
    void SetTexcoord(float u, float v);

    // Immediate mode
    void Begin(int mode);
    void End();
    void Vertex2(float x, float y);
    void Vertex3(float x, float y, float z);

    // Primitives
    void DrawLine(float x0, float y0, float x1, float y1);
    void DrawTriangle(float x1, float y1, float x2, float y2, float x3, float y3);
    void DrawRect(float x, float y, float width, float height, bool fill = true);
    void DrawQuad(float x, float y, float width, float height);
    void DrawCircle(float cx, float cy, float radius, int segments = 32);
    void DrawPolyline(const float* xyPairs, int pointCount);

    // Textured draw
    void DrawTexture(unsigned int textureId,
                     float dstX, float dstY, float dstW, float dstH,
                     float srcX = 0.0f, float srcY = 0.0f, float srcW = 0.0f, float srcH = 0.0f,
                     float pivotX = 0.0f, float pivotY = 0.0f, float rotationDeg = 0.0f);

    // Batch control
    void DrawRenderBatch();
    void BeginFrame();
    void EndFrame();

    // Text rendering (embedded 8x8 font)
    void drawText(float x, float y, float size, const char* text);
    float textWidth(float size, const char* text) const;

    // Projection
    void SetProjection(const Mat4& matrix);
    const Mat4& GetProjection() const { return mProjection; }

    // Stats
    void ResetStats();
    void PrintStats() const;
    const Stats& GetStats() const { return mStats; }

    // Color utilities
    static unsigned int PackColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a);
    static void UnpackColor(unsigned int packed, unsigned char& r, unsigned char& g,
                            unsigned char& b, unsigned char& a);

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

    // Internal methods
    void UpdateProjection();
    void FlushBatch();
    void ApplyDrawCalls();
    void SetupShaders();
    void SetupBuffers();
    void SetupTexture();
    void SetupFontTexture();
    void SubmitVertex(float x, float y, float z);
    void ApplyTransform(float& x, float& y, float& z);

    static const int MODE_LINES = 0x0001;
    static const int MODE_TRIANGLES = 0x0004;
    static const int MODE_QUADS = 0x0007;

    Config mConfig;
    Stats mStats;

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
    GLint mMvpLoc;
    GLint mTexLoc;
    GLuint mFontTexture;

    // Profiling
    clock_t mFrameStartTime;

    GLStateCacheManager* mStateCache;
};

} // namespace Aurora

#endif

 