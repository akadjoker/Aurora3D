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
#include <unordered_map>
#include <memory>
#include <cstdint>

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

// Depth/stencil compare function - used by Pass::setDepthFunc() and
 
enum CompareFunction
{
    CMPF_ALWAYS_FAIL = 0,
    CMPF_ALWAYS_PASS,
    CMPF_LESS,
    CMPF_LESS_EQUAL,
    CMPF_EQUAL,
    CMPF_NOT_EQUAL,
    CMPF_GREATER_EQUAL,
    CMPF_GREATER
};

// What a stencil op does to the stored value - RenderSystem::setStencilOp().
enum StencilOperation
{
    SOP_KEEP = 0,
    SOP_ZERO,
    SOP_REPLACE,
    SOP_INCREMENT,
    SOP_DECREMENT,
    SOP_INCREMENT_WRAP,
    SOP_DECREMENT_WRAP,
    SOP_INVERT
};

// Which rasterized face a stencil op / func applies to.
enum StencilFace
{
    SF_FRONT = 0,
    SF_BACK,
    SF_FRONT_AND_BACK
};

struct PassTextureUnit
{
    unsigned short unit;
    Texture* texture;           // current/only frame (null when using animation)
    std::string samplerName;

 
    float scaleX = 1.0f;
    float scaleY = 1.0f;
 
    std::vector<Texture*> frames;
    float fps;                  // frames per second (0 = no animation)
    float elapsed;              // internal accumulator - updated by Material::update()
    unsigned int currentFrame;

    PassTextureUnit(unsigned short u, Texture* t, const std::string& name)
        : unit(u), texture(t), samplerName(name),
          fps(0.0f), elapsed(0.0f), currentFrame(0) {}

    // Set animated texture sequence. Ownership stays with whoever created the textures.
    void setAnimatedTextures(const std::vector<Texture*>& texList, float framesPerSec)
    {
        frames = texList;
        fps = framesPerSec;
        elapsed = 0.0f;
        currentFrame = 0;
        texture = texList.empty() ? nullptr : texList[0];
    }

    // Advance animation; returns true if the active texture changed.
    bool update(float dt)
    {
        if (frames.empty() || fps <= 0.0f) return false;
        elapsed += dt;
        float period = 1.0f / fps;
        if (elapsed >= period)
        {
            elapsed -= period;
            currentFrame = (currentFrame + 1) % static_cast<unsigned int>(frames.size());
            texture = frames[currentFrame];
            return true;
        }
        return false;
    }

    Texture* activeTexture() const { return texture; }
};

class Pass
{
public:
    Pass();
    ~Pass() {}

    // Deep copy: duplicates all state, params, and texture units.  GL program
    // pointers are left null and re-resolved lazily during render via
    // createGpuProgram() (same as a freshly configured pass).
    Pass* clone() const;

    // mLinkedProgram is non-owning: GpuProgramManager caches linked programs
    // by shader-name pair and shares one across every Pass that references
    // the same vertex/fragment names (see GpuProgramManager::linkProgram()),
    // so it also owns releasing/deleting them - via
    // GpuProgramManager::removeAll(), not here.
    void release() {}

    void setVertexProgram(const std::string& name);
    void setFragmentProgram(const std::string& name);

    GpuProgram* getVertexProgram() const { return mVertexProgram; }
    GpuProgram* getFragmentProgram() const { return mFragmentProgram; }

    // Names survive even before createGpuProgram() has ever run (it's
    // lazy, resolved on first render) - MaterialSerializer::save() needs
    // these to work right after load(), not just after a render.
    const std::string& getVertexProgramName() const { return mVertexProgramName; }
    const std::string& getFragmentProgramName() const { return mFragmentProgramName; }

    void createGpuProgram();
    LinkedProgram* getLinkedProgram() const { return mLinkedProgram; }
    bool hasFailedToLink() const { return mProgramLinkFailed; }

    void addTextureUnit(unsigned short unit, Texture* texture, const std::string& samplerName);
    const std::vector<PassTextureUnit>& getTextureUnits() const { return mTextureUnits; }

    // UV tiling for an already-added unit (Ogre texture_unit's "scale"). No-op
    // if 'unit' was never added via addTextureUnit().
    void setTextureUnitScale(unsigned short unit, float scaleX, float scaleY);

    // Ogre's "anim_texture <basename> <numFrames> <fps>" - a frame-sequence
    // animated texture (e.g. the Fresnel demo's scrolling caustics). No-op
    // if 'unit' was never added via addTextureUnit(); PassTextureUnit::update()
    // (driven by Pass::update()/Material::update(), called once per frame by
    // MaterialManager::updateAll()) advances it.
    void setTextureUnitAnimated(unsigned short unit, const std::vector<Texture*>& frames, float fps);

    // Surface appearance data (Ogre pass ambient/diffuse/emissive) - pure
    // data, no shader/uniform-name knowledge. RenderSystem::applyPass()
    // uploads these to uAmbient/uDiffuse/uEmissive by fixed name every draw,
    // the same way it already does for uModel/uView/uProj - a material never
    // registers them as auto-constants.
    void setAmbient(const Vec3& c) { mAmbient = c; }
    const Vec3& getAmbient() const { return mAmbient; }
    void setDiffuse(const Vec3& c) { mDiffuse = c; }
    const Vec3& getDiffuse() const { return mDiffuse; }
    void setEmissive(const Vec3& c) { mEmissive = c; }
    const Vec3& getEmissive() const { return mEmissive; }

    // PBR surface constants, uploaded by RenderSystem as uMetallic/uRoughness/
    // uAO. The defaults describe a plain matte, non-metal, unoccluded surface,
    // which is what a material carrying only ambient/diffuse means - a
    // zero-initialised roughness would instead read as a perfect mirror and a
    // zero AO would multiply the ambient term away to black.
    void setMetallic(float v) { mMetallic = v; }
    float getMetallic() const { return mMetallic; }
    void setRoughness(float v) { mRoughness = v; }
    float getRoughness() const { return mRoughness; }
    void setAmbientOcclusion(float v) { mAO = v; }
    float getAmbientOcclusion() const { return mAO; }

    // Alpha testing: fragmentos com alfa abaixo deste limiar sao descartados.
    // 0 = desligado. E um campo e nao um named constant de proposito - os
    // uniforms mantem o valor entre draws, por isso um material que nao o
    // escrevesse herdaria o limiar do material anterior e ficaria com buracos.
    void setAlphaTest(float threshold) { mAlphaTest = threshold; }
    float getAlphaTest() const { return mAlphaTest; }

    // Rebinds an already-added unit to a different texture (e.g. a
    // post-process pass switching its input to the previous stage's output
    // every frame). No-op if 'unit' was never added via addTextureUnit().
    void setTextureUnitTexture(unsigned short unit, Texture* texture);

    // Advance texture frame animations. Call once per frame before rendering.
    void update(float dt)
    {
        for (auto& tu : mTextureUnits) tu.update(dt);
    }

    void setDepthWrite(bool enabled) { mDepthWrite = enabled; }
    bool getDepthWrite() const { return mDepthWrite; }

    void setDepthCheck(bool enabled) { mDepthCheck = enabled; }
    bool getDepthCheck() const { return mDepthCheck; }

    // CMPF_LESS (default) or CMPF_LESS_EQUAL. Additive per-light passes that
    // redraw geometry already in the depth buffer (same transform, same
    // depth) must use CMPF_LESS_EQUAL - with CMPF_LESS, float rounding makes
    // the depth test pass or fail unpredictably per-pixel (banding/acne).
    void setDepthFunc(CompareFunction func) { mDepthFunc = func; }
    CompareFunction getDepthFunc() const { return mDepthFunc; }

    // Biases this pass's depth values toward the camera (negative units), so
    // it reliably wins ties against geometry already in the depth buffer at
    // the same position (see GL_LEQUAL note above) while still being
    // correctly occluded by genuinely-closer, unrelated geometry - unlike
    // just disabling depth check, which breaks occlusion between different
    // objects entirely.
    void setDepthBias(float factor, float units) { mPolygonOffset = true; mPolygonOffsetFactor = factor; mPolygonOffsetUnits = units; }
    bool getDepthBiasEnabled() const { return mPolygonOffset; }
    float getDepthBiasFactor() const { return mPolygonOffsetFactor; }
    float getDepthBiasUnits() const { return mPolygonOffsetUnits; }

    void setCullingMode(CullMode mode) { mCullMode = mode; }
    CullMode getCullingMode() const { return mCullMode; }

    void setSceneBlending(SceneBlendFactor src, SceneBlendFactor dst) { mBlendSrc = src; mBlendDst = dst; mBlendEnabled = true; }
    bool getBlendEnabled() const { return mBlendEnabled; }
    SceneBlendFactor getBlendSrc() const { return mBlendSrc; }
    SceneBlendFactor getBlendDst() const { return mBlendDst; }

    GpuProgramParameters* getVertexProgramParameters() { return &mVSParams; }
    GpuProgramParameters* getFragmentProgramParameters() { return &mFSParams; }

    // Set only when this pass's vertex shader reads its model matrix from
    // the per-instance attribute stream (locations
    // RenderSystem::INSTANCE_MATRIX_ATTRIB_BASE..+3, one mat4) instead of
    // the uModel uniform. Off by default - instancing needs the shader's
    // cooperation, so a pass only gets batched into one instanced draw
    // (see ForwardPipeline::render()) once it's explicitly opted in;
    // everything else keeps drawing one object at a time exactly as today.
    void setSupportsInstancing(bool supported) { mSupportsInstancing = supported; }
    bool getSupportsInstancing() const { return mSupportsInstancing; }

private:
    std::string mVertexProgramName;
    std::string mFragmentProgramName;
    GpuProgram* mVertexProgram;
    GpuProgram* mFragmentProgram;
    LinkedProgram* mLinkedProgram;
    bool mProgramLinkFailed;
    bool mSupportsInstancing = false;

    std::vector<PassTextureUnit> mTextureUnits;

    bool mDepthWrite;
    bool mDepthCheck;
    CompareFunction mDepthFunc;
    bool mPolygonOffset;
    float mPolygonOffsetFactor;
    float mPolygonOffsetUnits;
    CullMode mCullMode;
    bool mBlendEnabled;
    SceneBlendFactor mBlendSrc;
    SceneBlendFactor mBlendDst;

    GpuProgramParameters mVSParams;
    GpuProgramParameters mFSParams;

    // Ogre pass defaults: ambient/diffuse white, emissive black.
    Vec3 mAmbient;
    Vec3 mDiffuse;
    Vec3 mEmissive;
    // Matte, non-metal, unoccluded - see the setters above for why these
    // must not be left zero-initialised.
    float mMetallic = 0.0f;
    float mRoughness = 1.0f;
    float mAO = 1.0f;
    float mAlphaTest = 0.0f;
};

class Technique
{
public:
    enum Scheme
    {
        SCHEME_DEFAULT = 0,
        SCHEME_FORWARD,
        SCHEME_GBUFFER,
        SCHEME_DEPTH_ONLY,
        SCHEME_SHADOW,
        SCHEME_PICKING
    };

    explicit Technique(Scheme scheme = SCHEME_DEFAULT, const std::string& name = std::string())
        : mScheme(scheme), mName(name) {}

    Pass* createPass();
    const std::vector<Pass*>& getPasses() const { return mPasses; }
    Technique* clone() const;

    Scheme getScheme() const { return mScheme; }
    const std::string& getName() const { return mName; }

    ~Technique()
    {
        for (Pass* p : mPasses) delete p;
    }

    // Release GL objects of all passes (memory freed in destructor).
    void release()
    {
        for (Pass* p : mPasses) p->release();
    }

private:
    Scheme mScheme;
    std::string mName;
    std::vector<Pass*> mPasses;
};

class Material
{
public:
    enum MaterialFlags : uint32_t
    {
        MF_NONE            = 0,
        MF_CAST_SHADOWS    = 1u << 0,
        MF_RECEIVE_SHADOWS = 1u << 1,
    };

    explicit Material(const std::string& name)
        : mName(name)
        , mId(sNextId++)
        , mFlags(MF_CAST_SHADOWS | MF_RECEIVE_SHADOWS)
    {}
    ~Material();

    // Release GL objects held by this material (memory freed in destructor).
    void release();

    // Convenience entry point for regular scene materials. It creates the
    // forward technique; pipeline-specific code should pass a scheme.
    Technique* createTechnique();
    Technique* createTechnique(Technique::Scheme scheme, const std::string& name = std::string());

    // getTechnique() selects Forward. Scheme lookup is strict by default: a
    // G-buffer pass must never execute a Forward/default shader by accident.
    Technique* getTechnique() const;
    Technique* getTechnique(Technique::Scheme scheme, bool fallbackToDefault = false) const;
    const std::vector<Technique*>& getTechniques() const { return mTechniques; }
    Pass* getBestPass(Technique::Scheme scheme = Technique::SCHEME_FORWARD,
                      bool fallbackToDefault = false) const;

    // Deep copy this material (all techniques/passes) under newName.
    Material* clone(const std::string& newName) const;

    // Advance texture frame animations for all passes. Call once per frame.
    void update(float dt);

    const std::string& getName() const { return mName; }

    // Stable, monotonically increasing ID assigned at creation.  Used by
    // RenderQueue::sortOpaque() to group items sharing the same material
    // (and therefore the same shader / state) together so the pipeline
    // doesn't bounce between programs unnecessarily.
    unsigned int getId() const { return mId; }

    // Shadow hints for a future shadow pass.  The forward/deferred pipelines
    // don't use them yet, but having them on the material now means demos
    // and tools can start tagging geometry correctly.
    bool getFlag(MaterialFlags f) const { return (mFlags & f) != 0; }
    void setFlag(MaterialFlags f, bool value)
    {
        if (value) mFlags |= f;
        else mFlags &= ~f;
    }
    bool getCastShadows() const { return getFlag(MF_CAST_SHADOWS); }
    void setCastShadows(bool cast) { setFlag(MF_CAST_SHADOWS, cast); }
    bool getReceiveShadows() const { return getFlag(MF_RECEIVE_SHADOWS); }
    void setReceiveShadows(bool recv) { setFlag(MF_RECEIVE_SHADOWS, recv); }

    // Symbolic shader-kind name (e.g. "default", "grass", "skybox") - never
    // a file path or uniform name. MaterialManager::createFromProgram()
    // resolves this to an actual vertex/fragment program pair once, at
    // creation time, via its program registry. "default" if never set.
    void setProgram(const std::string& program) { mProgram = program; }
    const std::string& getProgram() const { return mProgram; }

private:
    std::string mName;
    std::vector<Technique*> mTechniques;
    unsigned int mId;
    uint32_t mFlags;
    std::string mProgram = "default";

    static unsigned int sNextId;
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

    // Clone an existing material (looked up by srcName) and register the
    // copy under newName.  Returns nullptr if srcName doesn't exist.
    Material* clone(const std::string& srcName, const std::string& newName);
    void remove(const std::string& name);
    void removeAll();

    // Unlit flat-color material - no shader files/assets needed, the GLSL
    // is embedded (see Material.cpp, same pattern as Batch.cpp's built-in
    // shaders). Handy for quick placeholder/debug rendering (e.g. a mesh
    // with no bound material yet) without a demo hand-rolling its own
    // GpuProgram/Pass boilerplate.
    Material* createFlatColor(const std::string& name, const Vec3& color = Vec3(1.0f, 1.0f, 1.0f));

    // Creates a Material with one Pass wired to whatever vertex/fragment
    // program the given shader-kind ("default", "grass", "skybox", ...)
    // resolves to (loaded once and shared across every material using that
    // kind - see registerProgramKind()). The caller sets appearance data on
    // the returned material's pass (setAmbient/setDiffuse/setEmissive/
    // addTextureUnit) - this call only wires the shader.
    // Returns nullptr (logs an error) if 'program' was never registered -
    // including "default": nothing is registered implicitly, every demo
    // registers its own kinds (even "default") at startup, so two demos can
    // point "default" at entirely different shader files.
    Material* createFromProgram(const std::string& name, const std::string& program);

    // Registers a new shader kind - call this yourself before any material
    // uses it (createFromProgram()/loadSimpleLibrary() error out on an
    // unregistered kind, "default" included). e.g.
    // registerProgramKind("grass", "shaders/grass.vert", "shaders/grass.frag")).
    void registerProgramKind(const std::string& program, const std::string& vertexFile,
                             const std::string& fragmentFile);

    // Registers one entry of the program catalog (assets/shaders/
    // programs.default.json). Materials reference these by NAME and never see
    // a file path; adding a shader is editing that catalog, not the engine.
    void registerProgram(const std::string& name,
                         const std::string& vertexFile,
                         const std::string& fragmentFile,
                         const std::unordered_map<std::string, std::vector<float>>& params,
                         const std::unordered_map<std::string, AutoConstantType>& autoParams);

    bool hasProgram(const std::string& name) const
    { return mProgramKinds.find(name) != mProgramKinds.end(); }

    // The program a material gets when it names none. Always "standard".
    static const char* defaultProgramName() { return "standard"; }

    // Advances every loaded material's texture frame animations (see
    // Pass::setTextureUnitAnimated()). Call once per frame - global, not
    // per-mesh, since Pass/PassTextureUnit are the shared, deduplicated
    // objects a JSON material library or createFromProgram() hands out.
    void updateAll(float dt);

private:
    MaterialManager() {}
    std::unordered_map<std::string, Material*> mMaterials;

    struct ProgramKind
    {
        std::string vertexFile, fragmentFile;
        // Defaults declared by the program catalog, applied to every material
        // built from this program. Uniform names live HERE - the catalog is a
        // shader's own datasheet - never in a material.
        std::unordered_map<std::string, std::vector<float>> params;
        std::unordered_map<std::string, AutoConstantType> autoParams;
    };
    std::unordered_map<std::string, ProgramKind> mProgramKinds;
};

} // namespace Aurora

#endif
