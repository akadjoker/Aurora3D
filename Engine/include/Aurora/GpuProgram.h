/** ****************************************************************************
  Aurora-style GpuProgram (GLSL shader program).
**************************************************************************** */
#ifndef __GpuProgram_H__
#define __GpuProgram_H__

#include "Aurora/OpenGL.h"
#include <string>
#include <vector>
#include <map>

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

    // Links a compiled vertex+fragment shader pair into a GL program.
    // Returns 0 on failure (logged internally) - keeps raw GL program
    // creation out of Pass/Material, which only deal with names/handles.
    static GLuint linkProgram(GpuProgram* vertexProgram, GpuProgram* fragmentProgram);

private:
    GpuProgramManager() {}
    std::map<std::string, GpuProgram*> mPrograms;
};

} // namespace Aurora

#endif
