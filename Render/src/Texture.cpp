/** ****************************************************************************
  Texture / TextureManager implementation.
**************************************************************************** */
#include "Aurora/Texture.h"
#include "Aurora/Log.h"
#include "Aurora/GLStateCacheManager.h"
#include "Aurora/FileSystem.h"
#include "Aurora/ByteArray.h"
#include <algorithm>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#include "stb_image.h"

namespace Aurora
{

static GLenum pixelFormatToGL(PixelFormat pf, GLenum& format, GLenum& type, int& channels)
{
    switch (pf)
    {
        case PF_R8:
            format = GL_RED; type = GL_UNSIGNED_BYTE; channels = 1; return GL_RED;
        case PF_R8G8B8:
            format = GL_RGB; type = GL_UNSIGNED_BYTE; channels = 3; return GL_RGB;
        case PF_R8G8B8A8:
            format = GL_RGBA; type = GL_UNSIGNED_BYTE; channels = 4; return GL_RGBA;
        case PF_SRGB8A8:
            format = GL_RGBA; type = GL_UNSIGNED_BYTE; channels = 4; return GL_SRGB8_ALPHA8;
        case PF_A8R8G8B8:
            format = GL_BGRA; type = GL_UNSIGNED_BYTE; channels = 4; return GL_RGBA;
        case PF_DEPTH16:
            format = GL_DEPTH_COMPONENT; type = GL_UNSIGNED_SHORT; channels = 1; return GL_DEPTH_COMPONENT16;
        case PF_DEPTH24:
            format = GL_DEPTH_COMPONENT; type = GL_UNSIGNED_INT; channels = 1; return GL_DEPTH_COMPONENT24;
        case PF_DEPTH32:
            format = GL_DEPTH_COMPONENT; type = GL_FLOAT; channels = 1; return GL_DEPTH_COMPONENT32F;
        case PF_R16F:
            format = GL_RED; type = GL_FLOAT; channels = 1; return GL_R16F;
        case PF_RGBA16F:
            format = GL_RGBA; type = GL_FLOAT; channels = 4; return GL_RGBA16F;
        case PF_R16UI:
            format = GL_RED_INTEGER; type = GL_UNSIGNED_SHORT; channels = 1; return GL_R16UI;
        case PF_R32UI:
            format = GL_RED_INTEGER; type = GL_UNSIGNED_INT; channels = 1; return GL_R32UI;
        case PF_RGBA32F:
            format = GL_RGBA; type = GL_FLOAT; channels = 4; return GL_RGBA32F;
        default:
            format = GL_RGBA; type = GL_UNSIGNED_BYTE; channels = 4; return GL_RGBA;
    }
}

static void glFilterFromTextureFilter(TextureFilter filter, GLint& minFilter, GLint& magFilter)
{
    switch (filter)
    {
        case TFO_POINT:     minFilter = GL_NEAREST; magFilter = GL_NEAREST; break;
        case TFO_BILINEAR:  minFilter = GL_LINEAR;   magFilter = GL_LINEAR; break;
        case TFO_TRILINEAR: minFilter = GL_LINEAR_MIPMAP_LINEAR; magFilter = GL_LINEAR; break;
    }
}

static GLint glWrapFromAddressMode(TextureAddressMode mode)
{
    switch (mode)
    {
        case TAM_WRAP:   return GL_REPEAT;
        case TAM_CLAMP:  return GL_CLAMP_TO_EDGE;
        case TAM_MIRROR: return GL_MIRRORED_REPEAT;
    }
    return GL_REPEAT;
}

Texture::Texture(const std::string& name, TextureType type)
    : mName(name), mType(type), mTexture(0), mWidth(0), mHeight(0), mDepth(0),
      mMipLevels(1), mFormat(PF_UNKNOWN),
      mFilter(TFO_TRILINEAR), mAddressMode(TAM_WRAP)
{
}

Texture::~Texture()
{
    // GL handles are released explicitly via release(); the destructor only
    // frees CPU memory. Nothing to do here.
}

void Texture::release()
{
    if (mTexture)
    {
        GLStateCacheManager::getSingleton().deleteGLTexture(mType, mTexture);
        mTexture = 0;
    }
}

bool Texture::loadFromMemory(int width, int height, PixelFormat format, const void* data)
{
    mWidth = width;
    mHeight = height;
    mFormat = format;

    GLenum glFormat, glType;
    int channels;
    GLenum internal = pixelFormatToGL(format, glFormat, glType, channels);

    if (!mTexture)
        glGenTextures(1, &mTexture);

    GLint minFilter, magFilter;
    glFilterFromTextureFilter(mFilter, minFilter, magFilter);
    GLint wrap = glWrapFromAddressMode(mAddressMode);

    glBindTexture(mType, mTexture);
    glTexImage2D(mType, 0, internal, width, height, 0, glFormat, glType, data);
    glTexParameteri(mType, GL_TEXTURE_MIN_FILTER, minFilter);
    glTexParameteri(mType, GL_TEXTURE_MAG_FILTER, magFilter);
    glTexParameteri(mType, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(mType, GL_TEXTURE_WRAP_T, wrap);
    if (data && mFilter == TFO_TRILINEAR && format != PF_DEPTH16 && format != PF_DEPTH24 && format != PF_DEPTH32)
        glGenerateMipmap(mType);
    glBindTexture(mType, 0);

    return true;
}

bool Texture::loadFromFile(const std::string& name, bool srgb)
{
    ByteArray fileData = FileSystem::getSingleton().readBinary(name);
    if (fileData.empty())
    {
        Log::error("Texture::loadFromFile: could not read '%s'", name.c_str());
        return false;
    }

    int w, h, channelsInFile;
    unsigned char* pixels = stbi_load_from_memory(fileData.data(), static_cast<int>(fileData.size()),
        &w, &h, &channelsInFile, 4);
    if (!pixels)
    {
        Log::error("Texture::loadFromFile: decode failed for '%s': %s", name.c_str(), stbi_failure_reason());
        return false;
    }

    bool ok = loadFromMemory(w, h, srgb ? PF_SRGB8A8 : PF_R8G8B8A8, pixels);
    stbi_image_free(pixels);
    return ok;
}

bool Texture::loadHDRFromFile(const std::string& name)
{
    ByteArray fileData = FileSystem::getSingleton().readBinary(name);
    if (fileData.empty())
    {
        Log::error("Texture::loadHDRFromFile: could not read '%s'", name.c_str());
        return false;
    }

    int w, h, channelsInFile;
    float* pixels = stbi_loadf_from_memory(fileData.data(), static_cast<int>(fileData.size()),
        &w, &h, &channelsInFile, 4);
    if (!pixels)
    {
        Log::error("Texture::loadHDRFromFile: decode failed for '%s': %s", name.c_str(), stbi_failure_reason());
        return false;
    }
    bool ok = loadFromMemory(w, h, PF_RGBA16F, pixels);
    stbi_image_free(pixels);
    return ok;
}

bool Texture::loadCubeFromFiles(const std::string& baseName)
{
    // Ogre's separateUV suffixes, reordered into GL's face order
    // (+X,-X,+Y,-Y,+Z,-Z) rather than the order the script lists them in.
    static const char* kSuffix[6] = {"_rt", "_lf", "_up", "_dn", "_fr", "_bk"};

    const size_t dot = baseName.find_last_of('.');
    const std::string stem = (dot == std::string::npos) ? baseName : baseName.substr(0, dot);
    const std::string ext = (dot == std::string::npos) ? std::string() : baseName.substr(dot);

    std::string faces[6];
    for (int i = 0; i < 6; ++i)
        faces[i] = stem + kSuffix[i] + ext;
    return loadCubeFromFiles(faces);
}

bool Texture::loadCubeFromFiles(const std::string faces[6])
{
    if (mType != TEX_TYPE_CUBE)
    {
        Log::error("Texture::loadCubeFromFiles: '%s' is not a cube map texture", mName.c_str());
        return false;
    }

    // Decode all six before touching GL: a half-uploaded cube would sample as
    // garbage on the missing faces rather than failing outright.
    unsigned char* pixels[6] = {};
    int width = 0, height = 0;
    bool ok = true;
    for (int i = 0; i < 6 && ok; ++i)
    {
        ByteArray fileData = FileSystem::getSingleton().readBinary(faces[i]);
        if (fileData.empty())
        {
            Log::error("Texture::loadCubeFromFiles: could not read '%s'", faces[i].c_str());
            ok = false;
            break;
        }
        int w, h, channelsInFile;
        pixels[i] = stbi_load_from_memory(fileData.data(), static_cast<int>(fileData.size()),
                                          &w, &h, &channelsInFile, 4);
        if (!pixels[i])
        {
            Log::error("Texture::loadCubeFromFiles: decode failed for '%s': %s",
                       faces[i].c_str(), stbi_failure_reason());
            ok = false;
            break;
        }
        if (i == 0) { width = w; height = h; }
        // Cube faces must be square and all the same size, or the GL upload
        // silently produces an incomplete texture.
        if (w != width || h != height || w != h)
        {
            Log::error("Texture::loadCubeFromFiles: '%s' is %dx%d, expected square %dx%d",
                       faces[i].c_str(), w, h, width, height);
            ok = false;
            break;
        }
    }

    if (ok)
    {
        mWidth = width;
        mHeight = height;
        mDepth = 6;
        mMipLevels = 1;
        mFormat = PF_R8G8B8A8;

        GLenum glFormat, glType;
        int channels;
        GLenum internal = pixelFormatToGL(PF_R8G8B8A8, glFormat, glType, channels);
        if (!mTexture) glGenTextures(1, &mTexture);

        glBindTexture(GL_TEXTURE_CUBE_MAP, mTexture);
        for (int face = 0; face < 6; ++face)
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, internal,
                         width, height, 0, glFormat, glType, pixels[face]);

        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        // Clamp on all three axes: anything else shows visible seams where
        // adjacent faces meet.
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    }

    for (int i = 0; i < 6; ++i)
        if (pixels[i]) stbi_image_free(pixels[i]);
    return ok;
}

bool Texture::createCubeBuffer(int size, PixelFormat format, int mipLevels)
{
    if (mType != TEX_TYPE_CUBE || size <= 0 || mipLevels <= 0)
    {
        Log::error("Texture::createCubeBuffer: invalid cube '%s' size=%d mips=%d",
            mName.c_str(), size, mipLevels);
        return false;
    }

    mWidth = size;
    mHeight = size;
    mDepth = 6;
    mMipLevels = mipLevels;
    mFormat = format;

    GLenum glFormat, glType;
    int channels;
    GLenum internal = pixelFormatToGL(format, glFormat, glType, channels);
    if (!mTexture) glGenTextures(1, &mTexture);

    glBindTexture(GL_TEXTURE_CUBE_MAP, mTexture);
    for (int level = 0; level < mipLevels; ++level)
    {
        int levelSize = std::max(1, size >> level);
        for (int face = 0; face < 6; ++face)
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, level, internal,
                levelSize, levelSize, 0, glFormat, glType, nullptr);
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER,
        mipLevels > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_BASE_LEVEL, 0);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAX_LEVEL, mipLevels - 1);
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    return true;
}

void Texture::generateMipmaps()
{
    if (!mTexture) return;
    glBindTexture(mType, mTexture);
    glGenerateMipmap(mType);
    glBindTexture(mType, 0);
}

bool Texture::createDepthBuffer(int width, int height, PixelFormat depthFormat)
{
    mWidth = width;
    mHeight = height;
    mFormat = depthFormat;

    GLenum glFormat, glType;
    int channels;
    GLenum internal = pixelFormatToGL(depthFormat, glFormat, glType, channels);

    GLint minFilter, magFilter;
    glFilterFromTextureFilter(mFilter, minFilter, magFilter);
    GLint wrap = glWrapFromAddressMode(mAddressMode);

    if (!mTexture)
        glGenTextures(1, &mTexture);

    glBindTexture(GL_TEXTURE_2D, mTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, internal, width, height, 0, GL_DEPTH_COMPONENT, glType, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magFilter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    glBindTexture(GL_TEXTURE_2D, 0);

    return true;
}

bool Texture::createDepthArrayBuffer(int width, int height, int layers, PixelFormat depthFormat)
{
    if (mType != TEX_TYPE_2D_ARRAY)
    {
        Log::error("Texture::createDepthArrayBuffer: '%s' was not created as TEX_TYPE_2D_ARRAY", mName.c_str());
        return false;
    }

    mWidth = width;
    mHeight = height;
    mDepth = layers;
    mFormat = depthFormat;

    GLenum glFormat, glType;
    int channels;
    GLenum internal = pixelFormatToGL(depthFormat, glFormat, glType, channels);

    if (!mTexture)
        glGenTextures(1, &mTexture);

    glBindTexture(GL_TEXTURE_2D_ARRAY, mTexture);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, internal, width, height, layers, 0, GL_DEPTH_COMPONENT, glType, nullptr);
    // LINEAR (not a hardware compare sampler): shadow_csm.glsl does its own
    // manual multi-tap PCF (see Aurora_SampleCascadeLayer), fetching raw
    // depth via a plain sampler2DArray and comparing with step() itself,
    // rather than relying on sampler2DArrayShadow's GL_COMPARE_REF_TO_TEXTURE
    // mode - more predictable across GL3.3/GLES3.0/WebGL2 than trusting
    // every driver's shadow-array sampler path. LINEAR filtering still
    // applies (each tap reads a bilinearly-interpolated raw depth instead
    // of a single texel), which softens the per-tap value before the 5x5
    // grid of taps averages them - cheap sub-texel smoothing on top of the
    // PCF kernel, standard practice for manual (non-hardware-compare) PCF.
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);

    return true;
}

bool Texture::createArrayBuffer(int width, int height, int layers, PixelFormat format)
{
    if (mType != TEX_TYPE_2D_ARRAY)
    {
        Log::error("Texture::createArrayBuffer: '%s' was not created as TEX_TYPE_2D_ARRAY", mName.c_str());
        return false;
    }

    mWidth = width;
    mHeight = height;
    mDepth = layers;
    mFormat = format;

    GLenum glFormat, glType;
    int channels;
    GLenum internal = pixelFormatToGL(format, glFormat, glType, channels);

    GLint minFilter, magFilter;
    glFilterFromTextureFilter(mFilter, minFilter, magFilter);
    GLint wrap = glWrapFromAddressMode(mAddressMode);

    if (!mTexture)
        glGenTextures(1, &mTexture);

    glBindTexture(GL_TEXTURE_2D_ARRAY, mTexture);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, internal, width, height, layers, 0, glFormat, glType, nullptr);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, minFilter);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, magFilter);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, wrap);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);

    return true;
}

bool Texture::createDataBuffer2D(int width, int height, PixelFormat format)
{
    mWidth = width;
    mHeight = height;
    mFormat = format;

    GLenum glFormat, glType;
    int channels;
    GLenum internal = pixelFormatToGL(format, glFormat, glType, channels);

    if (!mTexture)
        glGenTextures(1, &mTexture);

    glBindTexture(mType, mTexture);
    glTexImage2D(mType, 0, internal, width, height, 0, glFormat, glType, nullptr);
    // Integer/data textures must never be filtered or mipmapped - GL rejects
    // LINEAR sampling on integer internal formats, and mips make no sense
    // for an index/data lookup table.
    glTexParameteri(mType, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(mType, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(mType, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(mType, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(mType, 0);

    return true;
}

void Texture::updateDataBuffer2D(int x, int y, int width, int height, const void* data)
{
    GLenum glFormat, glType;
    int channels;
    pixelFormatToGL(mFormat, glFormat, glType, channels);

    glBindTexture(mType, mTexture);
    glTexSubImage2D(mType, 0, x, y, width, height, glFormat, glType, data);
    glBindTexture(mType, 0);
}

void Texture::bind(unsigned int unit) const
{
    GLStateCacheManager::getSingleton().bindGLTexture(mType, unit, mTexture);
}

Texture* TextureManager::createManual(const std::string& name, TextureType type)
{
    Texture* t = new Texture(name, type);
    mTextures[name] = t;
    return t;
}

Texture* TextureManager::getByName(const std::string& name) const
{
    auto it = mTextures.find(name);
    return (it != mTextures.end()) ? it->second : nullptr;
}

void TextureManager::remove(const std::string& name)
{
    auto it = mTextures.find(name);
    if (it != mTextures.end())
    {
        it->second->release();
        delete it->second;
        mTextures.erase(it);
    }
}

void TextureManager::removeAll()
{
    for (auto& kv : mTextures)
    {
        kv.second->release();
        delete kv.second;
    }
    mTextures.clear();
}

TextureManager::~TextureManager()
{
    removeAll();
}

void TextureManager::set_flip_on_load(bool flip)
{
        
    stbi_set_flip_vertically_on_load(flip);
}

} // namespace Aurora
