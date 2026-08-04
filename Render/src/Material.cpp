/** ****************************************************************************
  Material implementation.
**************************************************************************** */
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Log.h"
#include <cstring>

namespace Aurora
{

unsigned int Material::sNextId = 0;

Pass::Pass()
    : mVertexProgram(nullptr), mFragmentProgram(nullptr), mLinkedProgram(nullptr), mProgramLinkFailed(false),
      mDepthWrite(true), mDepthCheck(true), mDepthFunc(CMPF_LESS),
      mPolygonOffset(false), mPolygonOffsetFactor(0.0f), mPolygonOffsetUnits(0.0f), mCullMode(CULL_ANTICLOCKWISE),
      mBlendEnabled(false), mBlendSrc(SBF_ONE), mBlendDst(SBF_ZERO)
{
}

void Pass::setVertexProgram(const std::string& name)
{
    if (mVertexProgramName == name) return;
    mVertexProgramName = name;
    mVertexProgram = nullptr;
    mLinkedProgram = nullptr;
    mProgramLinkFailed = false;
}

void Pass::setFragmentProgram(const std::string& name)
{
    if (mFragmentProgramName == name) return;
    mFragmentProgramName = name;
    mFragmentProgram = nullptr;
    mLinkedProgram = nullptr;
    mProgramLinkFailed = false;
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
    Technique* existing = getTechnique(Technique::SCHEME_DEFAULT, false);
    return existing ? existing : createTechnique(Technique::SCHEME_DEFAULT);
}

Technique* Material::createTechnique(Technique::Scheme scheme, const std::string& name)
{
    // There is deliberately one executable technique per scheme. Supporting
    // several variants requires an explicit capability/quality selector;
    // silently picking the first would make rendering depend on asset order.
    Technique* existing = getTechnique(scheme, false);
    if (existing) return existing;

    Technique* technique = new Technique(scheme, name);
    mTechniques.push_back(technique);
    return technique;
}

Technique* Material::getTechnique() const
{
    Technique* technique = getTechnique(Technique::SCHEME_DEFAULT, false);
    if (technique) return technique;
    return mTechniques.empty() ? nullptr : mTechniques.front();
}

Technique* Material::getTechnique(Technique::Scheme scheme, bool fallbackToDefault) const
{
    for (Technique* technique : mTechniques)
        if (technique && technique->getScheme() == scheme)
            return technique;

    if (fallbackToDefault && scheme != Technique::SCHEME_DEFAULT)
        return getTechnique(Technique::SCHEME_DEFAULT, false);
    return nullptr;
}

Pass* Material::getBestPass(Technique::Scheme scheme, bool fallbackToDefault) const
{
    Technique* technique = getTechnique(scheme, fallbackToDefault);
    if (!technique || technique->getPasses().empty()) return nullptr;
    return technique->getPasses()[0];
}

Material::~Material()
{
    for (Technique* technique : mTechniques) delete technique;
}

void Material::release()
{
    for (Technique* technique : mTechniques)
        if (technique) technique->release();
}

void Material::update(float dt)
{
    for (Technique* technique : mTechniques)
        if (technique)
            for (Pass* pass : technique->getPasses())
                pass->update(dt);
}

Pass* Technique::createPass()
{
    Pass* p = new Pass();
    mPasses.push_back(p);
    return p;
}

// ---------------------------------------------------------------------------
// Clone support
// ---------------------------------------------------------------------------

Pass* Pass::clone() const
{
    Pass* p = new Pass();
    p->mVertexProgramName = mVertexProgramName;
    p->mFragmentProgramName = mFragmentProgramName;
    // mVertexProgram / mFragmentProgram / mLinkedProgram are intentionally left
    // null — they carry no ownership and will be re-resolved from the program
    // names by createGpuProgram() on first render, exactly like a fresh pass.
    p->mTextureUnits = mTextureUnits;
    p->mDepthWrite = mDepthWrite;
    p->mDepthCheck = mDepthCheck;
    p->mDepthFunc = mDepthFunc;
    p->mPolygonOffset = mPolygonOffset;
    p->mPolygonOffsetFactor = mPolygonOffsetFactor;
    p->mPolygonOffsetUnits = mPolygonOffsetUnits;
    p->mCullMode = mCullMode;
    p->mBlendEnabled = mBlendEnabled;
    p->mBlendSrc = mBlendSrc;
    p->mBlendDst = mBlendDst;
    p->mVSParams = mVSParams;
    p->mFSParams = mFSParams;
    p->mSupportsInstancing = mSupportsInstancing;
    return p;
}

Technique* Technique::clone() const
{
    Technique* t = new Technique(mScheme, mName);
    for (Pass* p : mPasses)
        t->mPasses.push_back(p->clone());
    return t;
}

Material* Material::clone(const std::string& newName) const
{
    Material* m = new Material(newName);
    for (Technique* technique : mTechniques)
        if (technique) m->mTechniques.push_back(technique->clone());
    m->mFlags = mFlags;
    return m;
}

Material* MaterialManager::clone(const std::string& srcName, const std::string& newName)
{
    Material* src = getByName(srcName);
    if (!src)
    {
        Log::error("MaterialManager::clone - source '%s' not found", srcName.c_str());
        return nullptr;
    }
    if (getByName(newName))
    {
        Log::error("MaterialManager::clone - destination '%s' already exists", newName.c_str());
        return nullptr;
    }

    Material* m = src->clone(newName);
    mMaterials[newName] = m;
    return m;
}

Material* MaterialManager::create(const std::string& name)
{
    Material* existing = getByName(name);
    if (existing) return existing;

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
