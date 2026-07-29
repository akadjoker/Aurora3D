/** ****************************************************************************
  GpuProgram implementation.
**************************************************************************** */
#include "Aurora/GpuProgram.h"
#include "Aurora/Log.h"
#include <vector>
#include <cstring>

namespace Aurora
{

GpuProgram::GpuProgram(const std::string& name, const std::string& source, Type type)
    : mName(name), mSource(source), mType(type), mShader(0), mCompiled(false)
{
}

GpuProgram::~GpuProgram()
{
    if (mShader)
        glDeleteShader(mShader);
}

bool GpuProgram::compile()
{
    GLenum glType = GL_VERTEX_SHADER;
    if (mType == FRAGMENT_PROGRAM) glType = GL_FRAGMENT_SHADER;
    else if (mType == GEOMETRY_PROGRAM) glType = GL_GEOMETRY_SHADER;

    mShader = glCreateShader(glType);
    const char* src = mSource.c_str();
    glShaderSource(mShader, 1, &src, nullptr);
    glCompileShader(mShader);

    GLint ok;
    glGetShaderiv(mShader, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[1024];
        glGetShaderInfoLog(mShader, 1024, nullptr, log);
        mLog = log;
        Log::error("GpuProgram '%s' compile error:\n%s", mName.c_str(), log);
        return false;
    }
    mCompiled = true;
    return true;
}

GLuint GpuProgramManager::linkProgram(GpuProgram* vertexProgram, GpuProgram* fragmentProgram)
{
    GLuint program = glCreateProgram();
    glAttachShader(program, vertexProgram->getShaderHandle());
    glAttachShader(program, fragmentProgram->getShaderHandle());
    glLinkProgram(program);

    GLint ok;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[1024];
        glGetProgramInfoLog(program, 1024, nullptr, log);
        Log::error("GPU program link error:\n%s", log);
        glDeleteProgram(program);
        return 0;
    }
    return program;
}

GpuProgram* GpuProgramManager::createProgram(const std::string& name, const std::string& source, GpuProgram::Type type)
{
    GpuProgram* p = new GpuProgram(name, source, type);
    if (p->compile())
    {
        mPrograms[name] = p;
        return p;
    }
    delete p;
    return nullptr;
}

GpuProgram* GpuProgramManager::getByName(const std::string& name) const
{
    auto it = mPrograms.find(name);
    return (it != mPrograms.end()) ? it->second : nullptr;
}

void GpuProgramManager::remove(const std::string& name)
{
    auto it = mPrograms.find(name);
    if (it != mPrograms.end())
    {
        delete it->second;
        mPrograms.erase(it);
    }
}

void GpuProgramManager::removeAll()
{
    for (auto& kv : mPrograms)
        delete kv.second;
    mPrograms.clear();
}

GpuProgramManager::~GpuProgramManager()
{
    removeAll();
}

void GpuProgramParameters::setConstant(const std::string& name, const float* values, size_t count)
{
    std::vector<float> v(values, values + count);
    mFloatConstants[name] = std::move(v);
}

void GpuProgramParameters::setNamedConstant(const std::string& name, float v)
{
    mFloatConstants[name] = {v};
}

void GpuProgramParameters::setNamedConstant(const std::string& name, float x, float y, float z)
{
    mFloatConstants[name] = {x, y, z};
}

void GpuProgramParameters::setNamedConstant(const std::string& name, const float* m, size_t count)
{
    mFloatConstants[name].assign(m, m + count);
}

} // namespace Aurora
