  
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

private:
    std::string mName;
    std::string mSource;
    Type mType;
    GLuint mShader;
    bool mCompiled;
    std::string mLog;
};

class GpuProgramParameters
{
public:
    void setConstant(const std::string& name, const float* values, size_t count);
    void setNamedConstant(const std::string& name, float v);
    void setNamedConstant(const std::string& name, float x, float y, float z);
    void setNamedConstant(const std::string& name, const float* m, size_t count);

    const std::map<std::string, std::vector<float>>& getFloatConstants() const { return mFloatConstants; }

private:
    std::map<std::string, std::vector<float>> mFloatConstants;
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

    // --- Por location (para uniforms per-frame: uProj, uView, uModel) ---
    void setUniformMat4(GLint loc, const Mat4& m) const;
    void setUniform3f(GLint loc, float x, float y, float z) const;
    void setUniform1f(GLint loc, float v) const;
    void setUniform1i(GLint loc, int v) const;

    /** Location cacheado, ou -1 se não existe. */
    GLint getUniformLocation(const std::string& name) const;

    GLuint getProgramHandle() const { return mProgram; }
    bool isLinked() const { return mLinked; }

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
