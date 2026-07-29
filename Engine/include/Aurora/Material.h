/** ****************************************************************************
  Aurora-style Material / Technique / Pass (no parser, all in code).
  No OpenGL types in the public API.
**************************************************************************** */
#ifndef __Material_H__
#define __Material_H__

#include "Aurora/GpuProgram.h"
#include "Aurora/Texture.h"
#include "Aurora/Types.h"
#include <string>
#include <vector>
#include <map>
#include <memory>

namespace Aurora
{

enum CullMode
{
    CULL_NONE = 0,
    CULL_CLOCKWISE,
    CULL_ANTICLOCKWISE
};

enum SceneBlendFactor
{
    SBF_ONE = 0,
    SBF_ZERO,
    SBF_DEST_COLOUR,
    SBF_SOURCE_COLOUR,
    SBF_ONE_MINUS_DEST_COLOUR,
    SBF_ONE_MINUS_SOURCE_COLOUR,
    SBF_DEST_ALPHA,
    SBF_ONE_MINUS_DEST_ALPHA,
    SBF_SOURCE_ALPHA,
    SBF_ONE_MINUS_SOURCE_ALPHA
};

struct PassTextureUnit
{
    unsigned short unit;
    Texture* texture;
    std::string samplerName;

    PassTextureUnit(unsigned short u, Texture* t, const std::string& name)
        : unit(u), texture(t), samplerName(name) {}
};

class Pass
{
public:
    Pass();

    void setVertexProgram(const std::string& name);
    void setFragmentProgram(const std::string& name);

    GpuProgram* getVertexProgram() const { return mVertexProgram; }
    GpuProgram* getFragmentProgram() const { return mFragmentProgram; }

    void createGpuProgram();
    LinkedProgram* getLinkedProgram() const { return mLinkedProgram; }
    bool hasFailedToLink() const { return mProgramLinkFailed; }

    void addTextureUnit(unsigned short unit, Texture* texture, const std::string& samplerName);
    const std::vector<PassTextureUnit>& getTextureUnits() const { return mTextureUnits; }

    void setDepthWrite(bool enabled) { mDepthWrite = enabled; }
    bool getDepthWrite() const { return mDepthWrite; }

    void setDepthCheck(bool enabled) { mDepthCheck = enabled; }
    bool getDepthCheck() const { return mDepthCheck; }

    void setCullingMode(CullMode mode) { mCullMode = mode; }
    CullMode getCullingMode() const { return mCullMode; }

    void setSceneBlending(SceneBlendFactor src, SceneBlendFactor dst) { mBlendSrc = src; mBlendDst = dst; mBlendEnabled = true; }
    bool getBlendEnabled() const { return mBlendEnabled; }
    SceneBlendFactor getBlendSrc() const { return mBlendSrc; }
    SceneBlendFactor getBlendDst() const { return mBlendDst; }

    GpuProgramParameters* getVertexProgramParameters() { return &mVSParams; }
    GpuProgramParameters* getFragmentProgramParameters() { return &mFSParams; }

private:
    std::string mVertexProgramName;
    std::string mFragmentProgramName;
    GpuProgram* mVertexProgram;
    GpuProgram* mFragmentProgram;
    LinkedProgram* mLinkedProgram;
    bool mProgramLinkFailed;

    std::vector<PassTextureUnit> mTextureUnits;

    bool mDepthWrite;
    bool mDepthCheck;
    CullMode mCullMode;
    bool mBlendEnabled;
    SceneBlendFactor mBlendSrc;
    SceneBlendFactor mBlendDst;

    GpuProgramParameters mVSParams;
    GpuProgramParameters mFSParams;
};

class Technique
{
public:
    Pass* createPass();
    const std::vector<Pass*>& getPasses() const { return mPasses; }

    ~Technique()
    {
        for (Pass* p : mPasses) delete p;
    }

private:
    std::vector<Pass*> mPasses;
};

class Material
{
public:
    explicit Material(const std::string& name) : mName(name), mTechnique(nullptr) {}
    ~Material() { delete mTechnique; }

    Technique* createTechnique();
    Technique* getTechnique() const { return mTechnique; }
    Pass* getBestPass() const;

    const std::string& getName() const { return mName; }

private:
    std::string mName;
    Technique* mTechnique;
};

class MaterialManager
{
public:
    static MaterialManager& getSingleton()
    {
        static MaterialManager inst;
        return inst;
    }

    ~MaterialManager();

    Material* create(const std::string& name);
    Material* getByName(const std::string& name) const;
    void remove(const std::string& name);
    void removeAll();

private:
    MaterialManager() {}
    std::map<std::string, Material*> mMaterials;
};

} // namespace Aurora

#endif
