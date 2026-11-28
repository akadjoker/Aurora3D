#include "Aurora/ImageBasedLighting.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Texture.h"
#include "Aurora/TextureBuffer.h"
#include "Aurora/FrameBufferObject.h"
#include "Aurora/PostProcess.h"
#include "Aurora/Material.h"
#include "Aurora/Log.h"
#include <algorithm>

namespace Aurora
{
namespace
{
struct FaceBasis { Vec3 forward, right, up; };
const FaceBasis kFaces[6] = {
    { Vec3( 1, 0, 0), Vec3( 0, 0,-1), Vec3(0,-1, 0) },
    { Vec3(-1, 0, 0), Vec3( 0, 0, 1), Vec3(0,-1, 0) },
    { Vec3( 0, 1, 0), Vec3( 1, 0, 0), Vec3(0, 0, 1) },
    { Vec3( 0,-1, 0), Vec3( 1, 0, 0), Vec3(0, 0,-1) },
    { Vec3( 0, 0, 1), Vec3( 1, 0, 0), Vec3(0,-1, 0) },
    { Vec3( 0, 0,-1), Vec3(-1, 0, 0), Vec3(0,-1, 0) }
};

void setFaceBasis(Pass* pass, int face)
{
    GpuProgramParameters* p = pass->getFragmentProgramParameters();
    const FaceBasis& b = kFaces[face];
    p->setNamedConstant("uFaceForward", b.forward.x, b.forward.y, b.forward.z);
    p->setNamedConstant("uFaceRight", b.right.x, b.right.y, b.right.z);
    p->setNamedConstant("uFaceUp", b.up.x, b.up.y, b.up.z);
}

bool renderCube(RenderSystem& rs, FrameBufferObject& fbo, FullscreenPass& pass,
                Texture* destination, int size, int mipLevel)
{
    int levelSize = std::max(1, size >> mipLevel);
    for (int face = 0; face < 6; ++face)
    {
        fbo.attachColour(TextureBuffer(destination->getHandle(),
            GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, mipLevel, levelSize, levelSize));
        fbo.setDrawBuffers(1);
        if (!fbo.checkComplete()) return false;
        rs.setViewport(0, 0, levelSize, levelSize);
        rs.setClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        rs.clear(true, false, false);
        setFaceBasis(pass.getPass(), face);
        rs.renderFullscreenPass(pass.getPass());
        if (!pass.getPass()->getLinkedProgram()) return false;
    }
    return true;
}
}

ImageBasedLighting::ImageBasedLighting()
    : mEnvironment(nullptr), mIrradiance(nullptr), mPrefiltered(nullptr),
      mBRDFLUT(nullptr), mMaxReflectionLod(0.0f) {}

ImageBasedLighting::~ImageBasedLighting() {}

bool ImageBasedLighting::create(RenderSystem& rs, Texture* equirectangular,
                                int environmentSize, int irradianceSize,
                                int prefilterSize, int prefilterMipLevels,
                                int brdfLutSize)
{
    release();
    if (!equirectangular || equirectangular->getType() != TEX_TYPE_2D ||
        environmentSize <= 0 || irradianceSize <= 0 || prefilterSize <= 0 ||
        prefilterMipLevels <= 0 || brdfLutSize <= 0)
    {
        Log::error("ImageBasedLighting::create: invalid source or dimensions");
        return false;
    }

    int environmentMips = 1;
    for (int n = environmentSize; n > 1; n >>= 1) ++environmentMips;
    int maxPrefilterMips = 1;
    for (int n = prefilterSize; n > 1; n >>= 1) ++maxPrefilterMips;
    prefilterMipLevels = std::min(prefilterMipLevels, maxPrefilterMips);

    mEnvironment = new Texture("ibl_environment", TEX_TYPE_CUBE);
    mIrradiance = new Texture("ibl_irradiance", TEX_TYPE_CUBE);
    mPrefiltered = new Texture("ibl_prefiltered", TEX_TYPE_CUBE);
    mBRDFLUT = new Texture("ibl_brdf_lut", TEX_TYPE_2D);
    if (!mEnvironment->createCubeBuffer(environmentSize, PF_RGBA16F, environmentMips) ||
        !mIrradiance->createCubeBuffer(irradianceSize, PF_RGBA16F, 1) ||
        !mPrefiltered->createCubeBuffer(prefilterSize, PF_RGBA16F, prefilterMipLevels))
    {
        release();
        return false;
    }
    mBRDFLUT->setFilter(TFO_BILINEAR);
    mBRDFLUT->setAddressMode(TAM_CLAMP);
    if (!mBRDFLUT->loadFromMemory(brdfLutSize, brdfLutSize, PF_RGBA16F, nullptr))
    {
        release();
        return false;
    }

    FullscreenPass capture("shaders/pp_fullscreen.vert", "shaders/ibl_equirect_to_cube.frag");
    FullscreenPass irradiance("shaders/pp_fullscreen.vert", "shaders/ibl_irradiance.frag");
    FullscreenPass prefilter("shaders/pp_fullscreen.vert", "shaders/ibl_prefilter.frag");
    FullscreenPass brdf("shaders/pp_fullscreen.vert", "shaders/ibl_brdf_lut.frag");
    capture.getPass()->addTextureUnit(0, equirectangular, "uEquirectangularMap");
    irradiance.getPass()->addTextureUnit(0, mEnvironment, "uEnvironmentMap");
    prefilter.getPass()->addTextureUnit(0, mEnvironment, "uEnvironmentMap");
    prefilter.getPass()->getFragmentProgramParameters()->setNamedConstant(
        "uEnvironmentResolution", static_cast<float>(environmentSize));

    FrameBufferObject fbo;
    fbo.create();
    bool ok = renderCube(rs, fbo, capture, mEnvironment, environmentSize, 0);
    if (ok) mEnvironment->generateMipmaps();
    if (ok) ok = renderCube(rs, fbo, irradiance, mIrradiance, irradianceSize, 0);
    for (int mip = 0; ok && mip < prefilterMipLevels; ++mip)
    {
        float roughness = prefilterMipLevels > 1 ?
            static_cast<float>(mip) / static_cast<float>(prefilterMipLevels - 1) : 0.0f;
        prefilter.getPass()->getFragmentProgramParameters()->setNamedConstant("uRoughness", roughness);
        ok = renderCube(rs, fbo, prefilter, mPrefiltered, prefilterSize, mip);
    }

    if (ok)
    {
        fbo.attachColour(TextureBuffer(mBRDFLUT->getHandle(), GL_TEXTURE_2D, 0,
            brdfLutSize, brdfLutSize));
        fbo.setDrawBuffers(1);
        ok = fbo.checkComplete();
        if (ok)
        {
            rs.setViewport(0, 0, brdfLutSize, brdfLutSize);
            rs.setClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            rs.clear(true, false, false);
            rs.renderFullscreenPass(brdf.getPass());
            ok = brdf.getPass()->getLinkedProgram() != nullptr;
        }
    }

    FrameBufferObject::unbind();
    fbo.release();
    if (!ok)
    {
        release();
        return false;
    }
    mMaxReflectionLod = static_cast<float>(prefilterMipLevels - 1);
    return true;
}

void ImageBasedLighting::release()
{
    Texture* textures[] = { mEnvironment, mIrradiance, mPrefiltered, mBRDFLUT };
    for (Texture* texture : textures)
    {
        if (!texture) continue;
        texture->release();
        delete texture;
    }
    mEnvironment = mIrradiance = mPrefiltered = mBRDFLUT = nullptr;
    mMaxReflectionLod = 0.0f;
}

bool ImageBasedLighting::isReady() const
{
    return mEnvironment && mIrradiance && mPrefiltered && mBRDFLUT;
}
} // namespace Aurora
