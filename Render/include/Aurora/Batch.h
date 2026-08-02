  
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
    // Render-state flags for subsequent draw calls.
    void SetDepthTest(bool enabled) { mDepthTestEnabled = enabled; }
    void SetDepthWrite(bool enabled) { mDepthWriteEnabled = enabled; }
    void SetBlend(bool enabled) { mBlendEnabled = enabled; }
    void SetCullFace(bool enabled) { mCullFaceEnabled = enabled; }
    void SetDefault3DState();


    void SetClipRect(float x, float y, float width, float height);
    void SetClipRect(const FloatRect& rect);
    void ClearClipRect();
    bool IsClipEnabled() const { return mClipEnabled; }
    const FloatRect& GetClipRect() const { return mClipRect; }

    // Immediate mode
    void Begin(int mode);
    void End();
    void Vertex2(float x, float y);
    void Vertex3(float x, float y, float z);

    // Primitives
    void DrawLine(float x0, float y0, float x1, float y1);
    void DrawThickLine(float x0, float y0, float x1, float y1, float thickness);
    void DrawTriangle(float x1, float y1, float x2, float y2, float x3, float y3);
    void DrawRect(float x, float y, float width, float height, bool fill = true);
    void DrawQuad(float x, float y, float width, float height);
    void DrawCircle(float cx, float cy, float radius, int segments = 32);
    void DrawEllipse(float cx, float cy, float rx, float ry, bool fill = true, int segments = 32);
    void DrawArc(float cx, float cy, float radius, float startDeg, float endDeg, int segments = 32);
    void DrawRing(float cx, float cy, float rInner, float rOuter, bool fill = true, int segments = 32);
    void DrawPolygon(float cx, float cy, int sides, float radius, float rotDeg = 0.0f, bool fill = true);
    void DrawPolyline(const float* xyPairs, int pointCount);

    // 3D debug primitives — SetProjection(proj*view) before calling these.
    // All draw in immediate line mode; no depth test (use SetColor for colour).
    void DrawLine3D(float x0, float y0, float z0, float x1, float y1, float z1);

    // Wireframe
    void DrawWireBox(float minX, float minY, float minZ, float maxX, float maxY, float maxZ);
    void DrawWireSphere(float cx, float cy, float cz, float radius, int segments = 24);
    void DrawWireCylinder(float cx, float cy, float cz, float radius, float height, int segments = 24);
    void DrawWireCapsule(float cx, float cy, float cz, float radius, float height, int segments = 24);

    // Solid (flat-shaded, no normals — debug/preview use)
    void DrawSolidBox(float minX, float minY, float minZ, float maxX, float maxY, float maxZ);
    void DrawSolidSphere(float cx, float cy, float cz, float radius, int rings = 12, int segments = 24);
    void DrawSolidCylinder(float cx, float cy, float cz, float radius, float height, int segments = 24);
    void DrawSolidCapsule(float cx, float cy, float cz, float radius, float height, int rings = 8, int segments = 24);

    void DrawAxis(float x, float y, float z, float size = 1.0f); // X=red Y=green Z=blue
    // XZ grid at given Y - `slices` lines each `spacing` apart, centered on
    // the origin. If axes, the two lines crossing the origin are colored
    // (red along Z, green along X) instead of the default grey.
    void DrawWireGrid(float y, int slices, float spacing, bool axes = true);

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
    void DrawText(float x, float y, float size, const char* text);
    float TextWidth(float size, const char* text) const;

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
        // Render state snapshot captured at Begin() time, so ApplyDrawCalls()
        // can swap GL state per draw call instead of once for the whole flush.
        bool depthTest;
        bool depthWrite;
        bool blend;
        bool cullFace;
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
    void SubmitVertex(float x, float y, float z, float u, float v);
    void ApplyTransform(float& x, float& y, float& z);

    // Soft-clip helpers
    struct ClipVertex { float x, y, u, v; };
    int  ClipPolygonToRect(const ClipVertex* in, int inCount, ClipVertex* out) const;
    bool ClipSegmentToRect(float& x0, float& y0, float& x1, float& y1) const;
    void SubmitClippedQuad(float x0, float y0, float x1, float y1,
                           float x2, float y2, float x3, float y3);
    void SubmitClippedLine(float x0, float y0, float x1, float y1);
    // Transform + (if clip is enabled) clip a single segment/triangle before
    // submitting it. Used by all the line-loop / triangle-fan primitives
    // (circle, ellipse, arc, ring, polygon, ...) so they clip the same way
    // DrawRect/DrawLine do, without duplicating the clip-vs-no-clip branch
    // in every one of them. Must be called between Begin()/End().
    void EmitLine(float x0, float y0, float x1, float y1);
    void EmitTriangle(float x0, float y0, float x1, float y1, float x2, float y2);
    // Same as EmitTriangle but carries a real per-vertex UV through the clip,
    // instead of assuming solid-color/white-texture (u=v=0). Shared by
    // DrawTexture and DrawText (font glyph quads) so both clip correctly.
    void EmitTexturedTriangle(float x0, float y0, float u0, float v0,
                              float x1, float y1, float u1, float v1,
                              float x2, float y2, float u2, float v2);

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
    bool mDepthTestEnabled;
    bool mDepthWriteEnabled;
    bool mBlendEnabled;
    bool mCullFaceEnabled;

    // Soft clip rect (screen/world space, post-transform)
    bool mClipEnabled;
    FloatRect mClipRect;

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

 