/** ****************************************************************************
  Aurora Engine - render-to-texture target (FBO).
**************************************************************************** */
#ifndef __Aurora_RenderTexture_H__
#define __Aurora_RenderTexture_H__

#include "Aurora/RenderTarget.h"
#include "Aurora/Texture.h"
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

    void bind() override;
    void unbind() override;

    Texture* getColourTexture() const { return mColourTexture; }
    Texture* getDepthTexture() const { return mDepthTexture; }
    GLuint getFBO() const { return mFBO; }

private:
    PixelFormat mColourFormat;
    bool mDepthBuffer;
    GLuint mFBO;
    GLuint mDepthRenderbuffer;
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
