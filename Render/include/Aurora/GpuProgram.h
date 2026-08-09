  
#ifndef __GpuProgram_H__
#define __GpuProgram_H__

#include "Aurora/OpenGL.h"
#include "Aurora/Math.h"
#include <string>
#include <vector>
#include <unordered_map>

namespace Aurora
{

// GpuProgram::compile() prepends the right "#version ..." (and, on GLES,
// default precision qualifiers) itself, chosen from the AURORA_GL_* macro
// Aurora/OpenGL.h picked for this platform. Shader source files must NOT
// contain their own #version line - GLSL only allows one, and the engine's
// header always comes first.
class GpuProgram
{
public:
    enum Type
    {
        VERTEX_PROGRAM = 0,
        FRAGMENT_PROGRAM,
        GEOMETRY_PROGRAM
    };

    GpuProgram(const std::string& name, const std::string& source, Type type);
    ~GpuProgram();

    bool compile();
    bool isCompiled() const { return mCompiled; }
    GLuint getShaderHandle() const { return mShader; }
    const std::string& getName() const { return mName; }
    const std::string& getLog() const { return mLog; }

    // Set only by GpuProgramManager::createProgramFromFile() - lets
    // MaterialSerializer::save() write back the same "file" a material's
    // JSON originally referenced. Empty for a program created directly from
    // a source string (createProgram()).
    const std::string& getSourcePath() const { return mSourcePath; }
    void setSourcePath(const std::string& path) { mSourcePath = path; }

    // Release the GL shader; destructor never touches GL.
    void release();

private:
    std::string mName;
    std::string mSource;
    Type mType;
    GLuint mShader;
    bool mCompiled;
    std::string mLog;
    std::string mSourcePath;
};

// Auto-constant identifiers: values the RenderSystem computes and uploads
// automatically each draw, making materials versatile without per-shader glue.
enum AutoConstantType
{
    ACT_WORLD_MATRIX,             // uModel
    ACT_VIEW_MATRIX,              // uView
    ACT_PROJECTION_MATRIX,        // uProj
    ACT_WORLDVIEW_MATRIX,         // view * world
    ACT_VIEWPROJ_MATRIX,          // proj * view
    ACT_WORLDVIEWPROJ_MATRIX,     // proj * view * world
    ACT_INVERSE_VIEW_MATRIX,      // view^-1 (world-space camera basis)
    ACT_CAMERA_POSITION,          // vec3, world space
    ACT_TIME,                     // float seconds
    ACT_TEXTURE_VIEWPROJ_MATRIX,  // RTT camera viewProj, for projective texturing
    ACT_LIGHT_COUNT,              // int, number of active lights fed to this pass
    ACT_LIGHT_POSITION,           // vec3, indexed - world space (direction for LT_DIRECTIONAL)
    ACT_LIGHT_DIRECTION,          // vec3, indexed - world space, normalized
    ACT_LIGHT_DIFFUSE_COLOUR,     // vec3, indexed
    ACT_LIGHT_ATTENUATION         // vec4(range, constant, linear, quadratic), indexed
};

// Upper bound on lights fed into AutoParamSource/shaders per pass. Keep in
// sync with any GLSL array size using these auto-constants.
static const size_t AURORA_MAX_LIGHTS = 8;

// Skinning palette size. Both of these are injected into every shader as a
// #define by GpuProgram::compile(), so GLSL and C++ cannot drift apart - they
// used to be written out by hand in each shader file, and had already drifted
// (shadow_caster_alpha.vert declared 64 bones while every other shader said
// 90, which silently truncates any mesh with more - Sinbad has 69).
static const size_t AURORA_MAX_BONES = 90;

// Must match CascadedShadowMap::MAX_CASCADES - injected for the same reason.
static const size_t AURORA_MAX_CASCADES = 4;

// Per-light values the RenderSystem hands to shaders via ACT_LIGHT_*.
struct LightAutoParams
{
    Vec3 position;
    Vec3 direction;
    Vec3 diffuse;
    float range;
    float attenConstant, attenLinear, attenQuadratic;
};

// Per-draw source of values for auto-constants. Filled by the RenderSystem.
struct AutoParamSource
{
    Mat4 world;
    Mat4 view;
    Mat4 projection;
    Mat4 textureViewProj;   // projective texturing (e.g. reflection/refraction RTT)
    Vec3 cameraPosition;
    float time;

    LightAutoParams lights[AURORA_MAX_LIGHTS];
    size_t lightCount;

    AutoParamSource() : time(0.0f), lightCount(0) {}
};

class GpuProgramParameters
{
public:
    void setConstant(const std::string& name, const float* values, size_t count);
    void setNamedConstant(const std::string& name, float v);
    void setNamedConstant(const std::string& name, float x, float y, float z);
    void setNamedConstant(const std::string& name, const float* m, size_t count);

    const std::unordered_map<std::string, std::vector<float>>& getFloatConstants() const { return mFloatConstants; }

    // Auto-constants: uniforms whose value the RenderSystem fills automatically
    // each draw (world/view/proj matrices, camera position, time, etc.) - the
    // versatile-material mechanism, mirroring Ogre's named auto constants.
    void setNamedAutoConstant(const std::string& name, AutoConstantType type);

    // Indexed variant, for per-light auto-constants (ACT_LIGHT_*): index
    // selects which entry of AutoParamSource::lights to read from.
    void setNamedAutoConstant(const std::string& name, AutoConstantType type, size_t index);

    struct AutoConstantEntry
    {
        std::string name;
        AutoConstantType type;
        size_t index; // light index for ACT_LIGHT_*, unused otherwise
    };
    const std::vector<AutoConstantEntry>& getAutoConstants() const { return mAutoConstants; }

private:
    std::unordered_map<std::string, std::vector<float>> mFloatConstants;
    std::vector<AutoConstantEntry> mAutoConstants;
};

 
class LinkedProgram
{
public:
    LinkedProgram();
    ~LinkedProgram();

    /** Linka vertex + fragment shaders. Extrai e cacheia uniform locations. */
    bool link(GpuProgram* vertexProgram, GpuProgram* fragmentProgram);

    /** Linka vertex + geometry + fragment shaders. */
    bool link(GpuProgram* vertexProgram, GpuProgram* geometryProgram, GpuProgram* fragmentProgram);

 
    void bind() const;

    /** Aplica todas as float constants do params. */
    void bindParameters(const GpuProgramParameters& params);

    /** Aplica os auto-constants do params, computando os valores a partir de src. */
    void bindAutoConstants(const GpuProgramParameters& params, const AutoParamSource& src);

    // --- Por location (para uniforms per-frame: uProj, uView, uModel) ---
    void setUniformMat4(GLint loc, const Mat4& m) const;
    // Uploads `count` consecutive Mat4s in one call (e.g. uBoneMatrices[0]'s
    // location covers uBoneMatrices[0..count-1] - GLSL array uniforms are
    // consecutive locations) - cheaper than one setUniformMat4() per bone.
    void setUniformMat4Array(GLint loc, int count, const Mat4* matrices) const;
    void setUniform4f(GLint loc, float x, float y, float z, float w) const;
    void setUniform3f(GLint loc, float x, float y, float z) const;
    void setUniform2f(GLint loc, float x, float y) const;
    void setUniform1f(GLint loc, float v) const;
    void setUniform1i(GLint loc, int v) const;

    /** Location cacheado, ou -1 se não existe. */
    GLint getUniformLocation(const std::string& name) const;

    GLuint getProgramHandle() const { return mProgram; }
    bool isLinked() const { return mLinked; }

    // Release the GL program; destructor never touches GL.
    void release();

private:
    void extractUniforms();

    GLuint mProgram;
    bool mLinked;
    std::unordered_map<std::string, GLint> mUniforms;
};

class GpuProgramManager
{
public:
    static GpuProgramManager& getSingleton()
    {
        static GpuProgramManager inst;
        return inst;
    }

    ~GpuProgramManager();

    GpuProgram* createProgram(const std::string& name, const std::string& source, GpuProgram::Type type);

    // Same as createProgram(), but reads the source from a file via
    // FileSystem (so shader source lives as a real asset under
    // assets/shaders/, not a C++ string literal). Returns the existing
    // program if 'name' was already created/loaded.
    GpuProgram* createProgramFromFile(const std::string& name, const std::string& path, GpuProgram::Type type);

    GpuProgram* getByName(const std::string& name) const;
    void remove(const std::string& name);
    void removeAll();

    // Linked programs are cached by "vsName|fsName" (or "vsName|gsName|fsName")
    // so every Pass/Material that references the same shader names shares one
    // real GL program instead of each Pass linking (and leaking) its own -
    // this is what keeps a scene with many materials but few distinct
    // shaders down to a few real program switches, not one per material.
    LinkedProgram* linkProgram(GpuProgram* vertexProgram, GpuProgram* fragmentProgram);
    LinkedProgram* linkProgram(GpuProgram* vertexProgram, GpuProgram* geometryProgram, GpuProgram* fragmentProgram);

private:
    GpuProgramManager() {}
    std::unordered_map<std::string, GpuProgram*> mPrograms;
    std::unordered_map<std::string, LinkedProgram*> mLinkedPrograms;
};

} // namespace Aurora

#endif
