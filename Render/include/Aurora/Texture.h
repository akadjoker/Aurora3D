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
    TEX_TYPE_CUBE = GL_TEXTURE_CUBE_MAP
};

enum PixelFormat
{
    PF_UNKNOWN = 0,
    PF_R8G8B8,
    PF_R8G8B8A8,
    PF_A8R8G8B8,  // GL_BGRA
    PF_R8,
    PF_DEPTH16,
    PF_DEPTH24,
    PF_DEPTH32,
    PF_R16F,
    PF_RGBA16F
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

    bool loadFromMemory(int width, int height, PixelFormat format, const unsigned char* data);

    // Decodes an image file (PNG/JPG/TGA/BMP/...) via stb_image, resolved
    // through Aurora::FileSystem (same search-path convention as shaders),
    // and uploads it as PF_R8G8B8A8. Always forces 4 channels on decode so
    // callers don't need to branch on source format.
    bool loadFromFile(const std::string& name);

    bool createDepthBuffer(int width, int height, PixelFormat depthFormat);

    // Release the GL texture through the state cache. Called by the owner while
    // the GL context is alive; the destructor never touches GL.
    void release();

    void bind(unsigned int unit = 0) const;
    GLuint getHandle() const { return mTexture; }
    TextureType getType() const { return mType; }

    int getWidth() const { return mWidth; }
    int getHeight() const { return mHeight; }
    int getDepth() const { return mDepth; }
    PixelFormat getFormat() const { return mFormat; }
    const std::string& getName() const { return mName; }

private:
    std::string mName;
    TextureType mType;
    GLuint mTexture;
    int mWidth, mHeight, mDepth;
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
