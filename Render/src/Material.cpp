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
      mPolygonOffset(false), mPolygonOffsetFactor(0.0f), mPolygonOffsetUnits(0.0f), mCullMode(CULL_CLOCKWISE),
      mBlendEnabled(false), mBlendSrc(SBF_ONE), mBlendDst(SBF_ZERO),
      mAmbient(1.0f, 1.0f, 1.0f), mDiffuse(1.0f, 1.0f, 1.0f), mEmissive(0.0f, 0.0f, 0.0f)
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

void Pass::setTextureUnitScale(unsigned short unit, float scaleX, float scaleY)
{
    for (auto& tu : mTextureUnits)
    {
        if (tu.unit == unit)
        {
            tu.scaleX = scaleX;
            tu.scaleY = scaleY;
            return;
        }
    }
}

void Pass::setTextureUnitAnimated(unsigned short unit, const std::vector<Texture*>& frames, float fps)
{
    for (auto& tu : mTextureUnits)
    {
        if (tu.unit == unit)
        {
            tu.setAnimatedTextures(frames, fps);
            return;
        }
    }
}

Technique* Material::createTechnique()
{
    Technique* existing = getTechnique(Technique::SCHEME_FORWARD, false);
    return existing ? existing : createTechnique(Technique::SCHEME_FORWARD);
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
    return getTechnique(Technique::SCHEME_FORWARD, false);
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

namespace
{
// Embedded, no asset files needed - same convention as Batch.cpp's built-in
// shaders. uProj/uView/uModel are auto-uploaded by RenderSystem::applyPass/
// renderSubMesh, same as every other material.
const char* FlatColorVertexSource = R"(#version 330 core
layout(location = 0) in vec3 aPos;

uniform mat4 uProj;
uniform mat4 uView;
uniform mat4 uModel;

void main()
{
    gl_Position = uProj * uView * uModel * vec4(aPos, 1.0);
}
)";

const char* FlatColorFragmentSource = R"(#version 330 core
out vec4 FragColor;

uniform vec3 uColor;

void main()
{
    FragColor = vec4(uColor, 1.0);
}
)";
} // namespace

Material* MaterialManager::createFlatColor(const std::string& name, const Vec3& color)
{
    GpuProgramManager& gpm = GpuProgramManager::getSingleton();
    GpuProgram* vs = gpm.getByName("Aurora_FlatColor_vs");
    if (!vs) vs = gpm.createProgram("Aurora_FlatColor_vs", FlatColorVertexSource, GpuProgram::VERTEX_PROGRAM);
    GpuProgram* fs = gpm.getByName("Aurora_FlatColor_fs");
    if (!fs) fs = gpm.createProgram("Aurora_FlatColor_fs", FlatColorFragmentSource, GpuProgram::FRAGMENT_PROGRAM);

    Material* material = create(name);
    Pass* pass = material->createTechnique()->createPass();
    pass->setVertexProgram("Aurora_FlatColor_vs");
    pass->setFragmentProgram("Aurora_FlatColor_fs");
    pass->setDepthWrite(true);
    pass->setDepthCheck(true);
    pass->getFragmentProgramParameters()->setNamedConstant("uColor", color.x, color.y, color.z);
    return material;
}

void MaterialManager::registerProgram(const std::string& name,
                                      const std::string& vertexFile,
                                      const std::string& fragmentFile,
                                      const std::unordered_map<std::string, std::vector<float>>& params,
                                      const std::unordered_map<std::string, AutoConstantType>& autoParams)
{
    ProgramKind kind;
    kind.vertexFile = vertexFile;
    kind.fragmentFile = fragmentFile;
    kind.params = params;
    kind.autoParams = autoParams;
    mProgramKinds[name] = kind;
}

void MaterialManager::registerProgramKind(const std::string& program, const std::string& vertexFile,
                                          const std::string& fragmentFile)
{
    mProgramKinds[program] = ProgramKind{vertexFile, fragmentFile};
}

Material* MaterialManager::createFromProgram(const std::string& name, const std::string& program)
{
    // No kind is registered implicitly, "default" included - each demo
    // decides what its own "default" (and any other kind) actually is by
    // calling registerProgramKind() itself at startup. Two demos can point
    // "default" at completely different shader files.
    auto it = mProgramKinds.find(program);
    if (it == mProgramKinds.end())
    {
        Log::error("MaterialManager: unregistered program kind '%s' (material '%s')",
                   program.c_str(), name.c_str());
        return nullptr;
    }

    // One GpuProgram pair per kind, shared by every material using it -
    // GpuProgramManager::createProgramFromFile() already dedupes by name.
    const std::string vsName = "Aurora_Program_" + program + "_vs";
    const std::string fsName = "Aurora_Program_" + program + "_fs";
    GpuProgramManager& gpm = GpuProgramManager::getSingleton();
    if (!gpm.getByName(vsName) && !gpm.createProgramFromFile(vsName, it->second.vertexFile, GpuProgram::VERTEX_PROGRAM))
        return nullptr;
    if (!gpm.getByName(fsName) && !gpm.createProgramFromFile(fsName, it->second.fragmentFile, GpuProgram::FRAGMENT_PROGRAM))
        return nullptr;

    Material* material = create(name);
    material->setProgram(program);
    Pass* pass = material->createTechnique()->createPass();
    pass->setVertexProgram(vsName);
    pass->setFragmentProgram(fsName);

    // The catalog's default_params. Applied to both stages: bindParameters()
    // only sets uniforms the linked program actually declares, so a value
    // meant for the vertex side is simply ignored by the fragment side and
    // the caller never has to know which stage owns which name.
    for (const auto& kv : it->second.params)
    {
        pass->getVertexProgramParameters()->setNamedConstant(kv.first, kv.second.data(), kv.second.size());
        pass->getFragmentProgramParameters()->setNamedConstant(kv.first, kv.second.data(), kv.second.size());
    }
    for (const auto& kv : it->second.autoParams)
    {
        pass->getVertexProgramParameters()->setNamedAutoConstant(kv.first, kv.second);
        pass->getFragmentProgramParameters()->setNamedAutoConstant(kv.first, kv.second);
    }
    pass->setDepthWrite(true);
    pass->setDepthCheck(true);
    return material;
}

void MaterialManager::updateAll(float dt)
{
    for (auto& kv : mMaterials)
        if (kv.second) kv.second->update(dt);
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
