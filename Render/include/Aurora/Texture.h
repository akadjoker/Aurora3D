#ifndef __Texture_H__
#define __Texture_H__

#include "Aurora/OpenGL.h"
#include <string>
#include <unordered_map>

namespace Aurora
{

enum TextureType
{
    TEX_TYPE_2D = GL_TEXTURE_2D,
    TEX_TYPE_CUBE = GL_TEXTURE_CUBE_MAP,
    TEX_TYPE_2D_ARRAY = GL_TEXTURE_2D_ARRAY
};

enum PixelFormat
{
    PF_UNKNOWN = 0,
    PF_R8G8B8,
    PF_R8G8B8A8,
    // Igual ao anterior mas marcado como sRGB: o hardware converte para
    // linear na amostragem. Cores autoradas (albedo, emissive) estao em sRGB;
    // dados (normais, metallic/roughness, AO) NAO - converte-los estragaria
    // os valores.
    PF_SRGB8A8,
    PF_A8R8G8B8,  // GL_BGRA
    PF_R8,
    PF_DEPTH16,
    PF_DEPTH24,
    PF_DEPTH32,
    PF_R16F,
    PF_RGBA16F,
    // Integer/float formats for GPU-side data buffers (cluster light lists,
    // light data) - sampled with texelFetch, never filtered. Core in
    // GL3.3/GLES3.0/WebGL2, unlike GL_TEXTURE_BUFFER which none of the
    // mobile/web targets support.
    PF_R16UI,
    PF_R32UI,
    PF_RGBA32F
};


enum TextureFilter
{
    TFO_POINT = 0,       // GL_NEAREST
    TFO_BILINEAR,        // GL_LINEAR, no mip filtering
    TFO_TRILINEAR        // GL_LINEAR_MIPMAP_LINEAR
};

enum TextureAddressMode
{
    TAM_WRAP = 0,   // GL_REPEAT
    TAM_CLAMP,      // GL_CLAMP_TO_EDGE
    TAM_MIRROR      // GL_MIRRORED_REPEAT
};

class Texture
{
public:
    Texture(const std::string& name, TextureType type = TEX_TYPE_2D);
    ~Texture();

    // Sampler state applied by loadFromMemory()/createDepthBuffer(); set
    // before calling them (defaults: trilinear+wrap for colour, point+clamp
    // for depth, matching the previous hardcoded behaviour).
    void setFilter(TextureFilter filter) { mFilter = filter; }
    void setAddressMode(TextureAddressMode mode) { mAddressMode = mode; }
    TextureAddressMode getAddressMode() const { return mAddressMode; }

    bool loadFromMemory(int width, int height, PixelFormat format, const void* data);

    // Decodes an image file (PNG/JPG/TGA/BMP/...) via stb_image, resolved
    // through Aurora::FileSystem (same search-path convention as shaders),
    // and uploads it as PF_R8G8B8A8. Always forces 4 channels on decode so
    // callers don't need to branch on source format.
    // srgb: a textura contem cor autorada e deve ser convertida para linear
    // ao ser amostrada. Falso para mapas de dados (normais, MR, AO).
    bool loadFromFile(const std::string& name, bool srgb = false);

    // Floating-point equirectangular environment source. Decoded through
    // stb_image and uploaded without clamping HDR values.
    bool loadHDRFromFile(const std::string& name);

    // Loads a cube map from six image files, Ogre's "cubic_texture <base>
    // separateUV" convention: a base name like "morning.jpg" expands to
    // morning_rt/_lf/_up/_dn/_fr/_bk with the same extension, in the GL face
    // order (+X,-X,+Y,-Y,+Z,-Z). Requires mType == TEX_TYPE_CUBE.
    bool loadCubeFromFiles(const std::string& baseName);
    // Explicit six-file form, when the names don't follow that pattern.
    // Order is the GL one above, NOT Ogre's script order.
    bool loadCubeFromFiles(const std::string faces[6]);

    // Allocates all six faces and the requested mip chain. Rendering code
    // can attach individual faces/levels through TextureBuffer.
    bool createCubeBuffer(int size, PixelFormat format, int mipLevels = 1);
    void generateMipmaps();

    bool createDepthBuffer(int width, int height, PixelFormat depthFormat);

    // Depth texture array (GL_TEXTURE_2D_ARRAY) for cascaded shadow maps: one
    // layer per cascade, attached individually via TextureBuffer's layer
    // constructor + glFramebufferTextureLayer. Sampled in GLSL as a plain
    // sampler2DArray (NEAREST, no GL_TEXTURE_COMPARE_MODE) - shadow_csm.glsl
    // does its own manual multi-tap PCF compare rather than relying on
    // sampler2DArrayShadow's hardware compare path. Clamps to edge
    // (GL_CLAMP_TO_BORDER with a custom border colour isn't available on
    // GLES3.0/WebGL2, so the last cascade must be sized to always cover the
    // camera's far plane instead of relying on a white border). Requires
    // mType == TEX_TYPE_2D_ARRAY.
    bool createDepthArrayBuffer(int width, int height, int layers, PixelFormat depthFormat);

    // Generic colour GL_TEXTURE_2D_ARRAY (e.g. smoke-testing layered FBO
    // attachment, or any future per-layer colour data). Uses this Texture's
    // mFilter/mAddressMode like loadFromMemory(). Requires mType ==
    // TEX_TYPE_2D_ARRAY.
    bool createArrayBuffer(int width, int height, int layers, PixelFormat format);

    // Generic 2D data buffer sampled via texelFetch (no filtering, no mips) -
    // used to carry cluster light-index and light-data arrays on targets
    // without GL_TEXTURE_BUFFER (WebGL2/GLES3.0). Call updateDataBuffer2D()
    // to upload/re-upload a sub-region after the initial allocation.
    bool createDataBuffer2D(int width, int height, PixelFormat format);
    void updateDataBuffer2D(int x, int y, int width, int height, const void* data);

    // Release the GL texture through the state cache. Called by the owner while
    // the GL context is alive; the destructor never touches GL.
    void release();

    void bind(unsigned int unit = 0) const;
    GLuint getHandle() const { return mTexture; }
    TextureType getType() const { return mType; }

    int getWidth() const { return mWidth; }
    int getHeight() const { return mHeight; }
    int getDepth() const { return mDepth; }
    int getMipLevels() const { return mMipLevels; }
    PixelFormat getFormat() const { return mFormat; }
    const std::string& getName() const { return mName; }

private:
    std::string mName;
    TextureType mType;
    GLuint mTexture;
    int mWidth, mHeight, mDepth, mMipLevels;
    PixelFormat mFormat;
    TextureFilter mFilter;
    TextureAddressMode mAddressMode;
};

class TextureManager
{
public:
    static TextureManager& getSingleton()
    {
        static TextureManager inst;
        return inst;
    }

    ~TextureManager();

    void set_flip_on_load(bool flip);

    Texture* createManual(const std::string& name, TextureType type = TEX_TYPE_2D);
    Texture* getByName(const std::string& name) const;
    void remove(const std::string& name);
    void removeAll();

private:
    TextureManager() {}
    std::unordered_map<std::string, Texture*> mTextures;
};

} // namespace Aurora

#endif
