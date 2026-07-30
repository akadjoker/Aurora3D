/** ****************************************************************************
  Material implementation.
**************************************************************************** */
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Log.h"
#include <cstring>

namespace Aurora
{

Pass::Pass()
    : mVertexProgram(nullptr), mFragmentProgram(nullptr), mLinkedProgram(nullptr), mProgramLinkFailed(false),
      mDepthWrite(true), mDepthCheck(true), mCullMode(CULL_ANTICLOCKWISE),
      mBlendEnabled(false), mBlendSrc(SBF_ONE), mBlendDst(SBF_ZERO)
{
}

void Pass::setVertexProgram(const std::string& name)
{
    mVertexProgramName = name;
}

void Pass::setFragmentProgram(const std::string& name)
{
    mFragmentProgramName = name;
}

void Pass::createGpuProgram()
{
    // Only ever attempt this once: on failure, retrying every frame would
    // spam the log and re-run the (pointless) name lookup forever.
    if (mProgramLinkFailed) return;

    mVertexProgram = GpuProgramManager::getSingleton().getByName(mVertexProgramName);
    mFragmentProgram = GpuProgramManager::getSingleton().getByName(mFragmentProgramName);

    if (!mVertexProgram || !mFragmentProgram)
    {
        Log::error("Pass missing vertex/fragment program");
        mProgramLinkFailed = true;
        return;
    }

    mLinkedProgram = GpuProgramManager::getSingleton().linkProgram(mVertexProgram, mFragmentProgram);
    if (!mLinkedProgram)
        mProgramLinkFailed = true;
}

void Pass::addTextureUnit(unsigned short unit, Texture* texture, const std::string& samplerName)
{
    mTextureUnits.emplace_back(unit, texture, samplerName);
}

void Pass::setTextureUnitTexture(unsigned short unit, Texture* texture)
{
    for (auto& tu : mTextureUnits)
    {
        if (tu.unit == unit)
        {
            tu.texture = texture;
            tu.frames.clear();
            return;
        }
    }
}

Technique* Material::createTechnique()
{
    mTechnique = new Technique();
    return mTechnique;
}

Pass* Material::getBestPass() const
{
    if (!mTechnique || mTechnique->getPasses().empty()) return nullptr;
    return mTechnique->getPasses()[0];
}

Pass* Technique::createPass()
{
    Pass* p = new Pass();
    mPasses.push_back(p);
    return p;
}

Material* MaterialManager::create(const std::string& name)
{
    Material* m = new Material(name);
    mMaterials[name] = m;
    return m;
}

Material* MaterialManager::getByName(const std::string& name) const
{
    auto it = mMaterials.find(name);
    return (it != mMaterials.end()) ? it->second : nullptr;
}

void MaterialManager::remove(const std::string& name)
{
    auto it = mMaterials.find(name);
    if (it != mMaterials.end())
    {
        it->second->release();
        delete it->second;
        mMaterials.erase(it);
    }
}

void MaterialManager::removeAll()
{
    for (auto& kv : mMaterials)
    {
        kv.second->release();
        delete kv.second;
    }
    mMaterials.clear();
}

MaterialManager::~MaterialManager()
{
    removeAll();
}

} // namespace Aurora
