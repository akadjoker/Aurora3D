#ifndef __Aurora_RenderTexture_H__
#define __Aurora_RenderTexture_H__

#include "Aurora/RenderTarget.h"
#include "Aurora/Texture.h"
#include "Aurora/FrameBufferObject.h"
#include "Aurora/OpenGL.h"
#include <map>
#include <memory>

namespace Aurora
{

class RenderTexture : public RenderTarget
{
public:
    RenderTexture(const std::string& name, int width, int height, PixelFormat colourFormat = PF_R8G8B8A8, bool depthBuffer = true);
    ~RenderTexture();

    bool create();

    // Release all GL objects owned by this render texture (FBO + textures).
    // Called by the owning manager while the GL context is alive.
    void release();

    void bind() override;
    void unbind() override;

    Texture* getColourTexture() const { return mColourTexture; }
    Texture* getDepthTexture() const { return mDepthTexture; }
    GLuint getFBO() const { return mFBO.getFBO(); }

private:
    PixelFormat mColourFormat;
    bool mDepthBuffer;
    FrameBufferObject mFBO;
    Texture* mColourTexture;
    Texture* mDepthTexture;
};

class RenderTextureManager
{
public:
    static RenderTextureManager& getSingleton()
    {
        static RenderTextureManager inst;
        return inst;
    }

    ~RenderTextureManager();

    RenderTexture* createManual(const std::string& name, int width, int height,
                                PixelFormat colourFormat = PF_R8G8B8A8, bool depthBuffer = true);
    RenderTexture* getByName(const std::string& name) const;
    void remove(const std::string& name);
    void removeAll();

private:
    RenderTextureManager() {}
    std::map<std::string, RenderTexture*> mRenderTextures;
};

} // namespace Aurora

#endif
