/** ****************************************************************************
  Aurora-style Texture / TextureManager.
**************************************************************************** */
#ifndef __Texture_H__
#define __Texture_H__

#include "Aurora/OpenGL.h"
#include <string>
#include <map>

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
    PF_DEPTH32
};

// Mirrors Ogre's FilterOptions/TextureFilterOptions: min/mag filter plus
// whether mip levels are sampled at all.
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
    bool createDepthBuffer(int width, int height, PixelFormat depthFormat);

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
    std::map<std::string, Texture*> mTextures;
};

} // namespace Aurora

#endif
