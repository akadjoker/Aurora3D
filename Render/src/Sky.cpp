/** ****************************************************************************
  Sky implementation - see Sky.h for why this isn't a scene node.
**************************************************************************** */
#include "Aurora/Sky.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Texture.h"
#include "Aurora/Log.h"

namespace Aurora
{

namespace
{
// Shader files rather than embedded strings on purpose: the procedural sky is
// meant to be tuned by eye, and a file can be edited and re-run without
// rebuilding the engine.
struct SkyShaderFiles { const char* vertex; const char* fragment; const char* name; };

SkyShaderFiles filesFor(Sky::Mode mode)
{
    switch (mode)
    {
        case Sky::SKY_BOX:  return {"shaders/sky.vert", "shaders/sky_box.frag", "box"};
        case Sky::SKY_DOME: return {"shaders/sky.vert", "shaders/sky_dome.frag", "dome"};
        case Sky::SKY_PLANE: return {"shaders/sky.vert", "shaders/sky_plane.frag", "plane"};
        default:            return {"shaders/sky.vert", "shaders/sky_procedural.frag", "procedural"};
    }
}
} // namespace

Sky::~Sky()
{
    release();
}

void Sky::release()
{
    delete mProceduralPass; mProceduralPass = nullptr;
    delete mBoxPass;        mBoxPass = nullptr;
    delete mDomePass;       mDomePass = nullptr;
    delete mPlanePass;      mPlanePass = nullptr;
}

void Sky::setProcedural()
{
    mMode = SKY_PROCEDURAL;
    mTexture = nullptr;
    mEnabled = true;
}

void Sky::setSkyBox(Texture* cubeMap)
{
    if (!cubeMap)
    {
        Log::error("Sky::setSkyBox - null texture");
        return;
    }
    if (cubeMap->getType() != TEX_TYPE_CUBE)
    {
        // Sampling a 2D texture through samplerCube is undefined, so this
        // would show as garbage rather than an error - catch it here.
        Log::error("Sky::setSkyBox - '%s' is not a cube map (use setSkyDome for a 2D equirectangular map)",
                   cubeMap->getName().c_str());
        return;
    }
    mMode = SKY_BOX;
    mTexture = cubeMap;
    mEnabled = true;
}

void Sky::setSkyPlane(Texture* texture, float height, float tiling)
{
    if (!texture)
    {
        Log::error("Sky::setSkyPlane - null texture");
        return;
    }
    mMode = SKY_PLANE;
    mTexture = texture;
    mPlaneHeight = height;
    mPlaneTiling = tiling;
    mEnabled = true;
}

void Sky::setSkyDome(Texture* equirect)
{
    if (!equirect)
    {
        Log::error("Sky::setSkyDome - null texture");
        return;
    }
    if (equirect->getType() != TEX_TYPE_2D)
    {
        Log::error("Sky::setSkyDome - '%s' is not a 2D texture (use setSkyBox for a cube map)",
                   equirect->getName().c_str());
        return;
    }
    mMode = SKY_DOME;
    mTexture = equirect;
    mEnabled = true;
}

Pass* Sky::ensurePass(Mode mode)
{
    Pass** slot = nullptr;
    switch (mode)
    {
        case SKY_BOX:  slot = &mBoxPass; break;
        case SKY_DOME: slot = &mDomePass; break;
        case SKY_PLANE: slot = &mPlanePass; break;
        case SKY_PROCEDURAL: slot = &mProceduralPass; break;
        default: return nullptr;
    }
    if (*slot) return *slot;

    const SkyShaderFiles files = filesFor(mode);
    const std::string vsName = std::string("Aurora_Sky_") + files.name + "_vs";
    const std::string fsName = std::string("Aurora_Sky_") + files.name + "_fs";

    GpuProgramManager& gpm = GpuProgramManager::getSingleton();
    if (!gpm.getByName(vsName) && !gpm.createProgramFromFile(vsName, files.vertex, GpuProgram::VERTEX_PROGRAM))
        return nullptr;
    if (!gpm.getByName(fsName) && !gpm.createProgramFromFile(fsName, files.fragment, GpuProgram::FRAGMENT_PROGRAM))
        return nullptr;

    Pass* pass = new Pass();
    pass->setVertexProgram(vsName);
    pass->setFragmentProgram(fsName);
    // The sky fills whatever the opaque pass didn't cover and must never
    // occlude it, so it neither tests nor writes depth. renderFullscreenPass()
    // forces both off anyway; setting them here keeps the Pass honest if it's
    // ever drawn through another path.
    pass->setDepthCheck(false);
    pass->setDepthWrite(false);
    pass->setCullingMode(CULL_NONE);
    if (mode != SKY_PROCEDURAL)
        pass->addTextureUnit(0, nullptr, "uSkyTex");
    if (mode == SKY_PLANE)
    {
        // The layer fades out at the horizon (see sky_plane.frag), so it has
        // to blend rather than replace - unlike the other modes, which are
        // opaque backgrounds.
        pass->setSceneBlending(SBF_SOURCE_ALPHA, SBF_ONE_MINUS_SOURCE_ALPHA);
    }

    *slot = pass;
    return pass;
}

void Sky::render(RenderSystem& rs, const Mat4& view, const Mat4& proj,
                 const Vec3& cameraPosition, const Vec3& sunDir, const Vec3& ambient)
{
    if (!isActive()) return;

    Pass* pass = ensurePass(mMode);
    if (!pass) return;

    if (mMode != SKY_PROCEDURAL)
    {
        if (!mTexture) return;
        pass->setTextureUnitTexture(0, mTexture);
    }

    // Rebuilding the view ray needs the inverse of the combined matrix; the
    // fullscreen triangle itself carries no transform.
    const Mat4 invViewProj = Mat4::Inverse(proj * view);

    GpuProgramParameters* fp = pass->getFragmentProgramParameters();
    fp->setNamedConstant("uInvViewProj", invViewProj.x, 16);
    fp->setNamedConstant("uCameraPosition", cameraPosition.x, cameraPosition.y, cameraPosition.z);
    if (mMode == SKY_PROCEDURAL)
    {
        fp->setNamedConstant("uSunDir", sunDir.x, sunDir.y, sunDir.z);
        fp->setNamedConstant("uAmbient", ambient.x, ambient.y, ambient.z);
    }
    else if (mMode == SKY_PLANE)
    {
        fp->setNamedConstant("uPlaneHeight", mPlaneHeight);
        fp->setNamedConstant("uPlaneTiling", mPlaneTiling);
    }

    // Drawn last: keep the pass's own LEQUAL depth test so opaque geometry
    // already in the buffer rejects the sky pixels it covers.
    if (!mDrawFirst)
    {
        pass->setDepthCheck(true);
        pass->setDepthFunc(CMPF_LESS_EQUAL);
        pass->setDepthWrite(false);
    }
    else
    {
        pass->setDepthCheck(false);
        pass->setDepthWrite(false);
    }
    rs.renderFullscreenPass(pass, !mDrawFirst);
}

} // namespace Aurora
