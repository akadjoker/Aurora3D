  
#ifndef __GpuProgram_H__
#define __GpuProgram_H__

#include "Aurora/OpenGL.h"
#include "Aurora/Math.h"
#include <string>
#include <vector>
#include <map>
#include <unordered_map>

namespace Aurora
{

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

    // Release the GL shader; destructor never touches GL.
    void release();

private:
    std::string mName;
    std::string mSource;
    Type mType;
    GLuint mShader;
    bool mCompiled;
    std::string mLog;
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
    ACT_TEXTURE_VIEWPROJ_MATRIX   // RTT camera viewProj, for projective texturing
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

    AutoParamSource() : time(0.0f) {}
};

class GpuProgramParameters
{
public:
    void setConstant(const std::string& name, const float* values, size_t count);
    void setNamedConstant(const std::string& name, float v);
    void setNamedConstant(const std::string& name, float x, float y, float z);
    void setNamedConstant(const std::string& name, const float* m, size_t count);

    const std::map<std::string, std::vector<float>>& getFloatConstants() const { return mFloatConstants; }

    // Auto-constants: uniforms whose value the RenderSystem fills automatically
    // each draw (world/view/proj matrices, camera position, time, etc.) - the
    // versatile-material mechanism, mirroring Ogre's named auto constants.
    void setNamedAutoConstant(const std::string& name, AutoConstantType type);

    struct AutoConstantEntry
    {
        std::string name;
        AutoConstantType type;
    };
    const std::vector<AutoConstantEntry>& getAutoConstants() const { return mAutoConstants; }

private:
    std::map<std::string, std::vector<float>> mFloatConstants;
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
    void setUniform3f(GLint loc, float x, float y, float z) const;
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
    GpuProgram* getByName(const std::string& name) const;
    void remove(const std::string& name);
    void removeAll();

    /** Linka vertex + fragment. Retorna nullptr se falhar. */
    LinkedProgram* linkProgram(GpuProgram* vertexProgram, GpuProgram* fragmentProgram);

    /** Linka vertex + geometry + fragment. Retorna nullptr se falhar. */
    LinkedProgram* linkProgram(GpuProgram* vertexProgram, GpuProgram* geometryProgram, GpuProgram* fragmentProgram);

private:
    GpuProgramManager() {}
    std::map<std::string, GpuProgram*> mPrograms;
};

} // namespace Aurora

#endif
