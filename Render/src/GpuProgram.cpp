/** ****************************************************************************
  GpuProgram implementation.
**************************************************************************** */
#include "Aurora/GpuProgram.h"
#include "Aurora/Log.h"
#include "Aurora/FileSystem.h"
#include <algorithm>
#include <vector>
#include <cstring>

namespace Aurora
{

// GLSL has no #include, so shared chunks (shadow_csm.glsl, forward3d_lighting
// .glsl, ...) are pulled in via a line of the form:
//   #pragma include "shadow_csm.glsl"
// resolved textually against FileSystem (same search-path convention as any
// other shader), recursively, before the source ever reaches glShaderSource.
// includeStack both guards against multiple-inclusion (a chunk pulled in by
// two different pieces of a shader is only spliced in once) and infinite
// recursion (a cycle just stops re-including, it doesn't hang).
static std::string resolveShaderIncludes(const std::string& source, std::vector<std::string>& includeStack, int depth = 0)
{
    if (depth > 16)
    {
        Log::error("GpuProgram: #pragma include nested too deep (cycle?)");
        return source;
    }

    std::string result;
    result.reserve(source.size());
    size_t pos = 0;
    const std::string kDirective = "#pragma include";

    while (pos < source.size())
    {
        size_t lineEnd = source.find('\n', pos);
        size_t lineLen = (lineEnd == std::string::npos ? source.size() : lineEnd) - pos;
        std::string line = source.substr(pos, lineLen);

        size_t trimStart = line.find_first_not_of(" \t");
        if (trimStart != std::string::npos && line.compare(trimStart, kDirective.size(), kDirective) == 0)
        {
            size_t q1 = line.find('"', trimStart + kDirective.size());
            size_t q2 = (q1 != std::string::npos) ? line.find('"', q1 + 1) : std::string::npos;
            if (q1 != std::string::npos && q2 != std::string::npos && q2 > q1)
            {
                std::string incName = line.substr(q1 + 1, q2 - q1 - 1);
                if (std::find(includeStack.begin(), includeStack.end(), incName) == includeStack.end())
                {
                    std::string incSource = FileSystem::getSingleton().readText(incName);
                    if (incSource.empty())
                    {
                        Log::error("GpuProgram: #pragma include \"%s\" not found", incName.c_str());
                    }
                    else
                    {
                        includeStack.push_back(incName);
                        result += resolveShaderIncludes(incSource, includeStack, depth + 1);
                        result += "\n";
                    }
                }
            }
            else
            {
                Log::error("GpuProgram: malformed #pragma include line: '%s'", line.c_str());
            }
        }
        else
        {
            result += line;
            result += "\n";
        }

        if (lineEnd == std::string::npos) break;
        pos = lineEnd + 1;
    }

    return result;
}

GpuProgram::GpuProgram(const std::string& name, const std::string& source, Type type)
    : mName(name), mSource(source), mType(type), mShader(0), mCompiled(false)
{
}

GpuProgram::~GpuProgram()
{
    // GL shader is freed via release(); the destructor only frees CPU memory.
}

void GpuProgram::release()
{
    if (mShader)
    {
        glDeleteShader(mShader);
        mShader = 0;
    }
}

// Desktop/Apple compile against a desktop GL3.3 core context (glad/gl3.h);
// Android/Web build against GLES 3.0/WebGL2, which needs "300 es" plus
// explicit default precision (GLSL ES has no implicit default for floats).
// Vertex/fragment/geometry sources are otherwise written to be shared
// as-is across all four - no #ifdef soup per shader file.
// Engine-wide constants every shader can rely on, injected rather than
// duplicated per file. Anything that must agree between C++ and GLSL belongs
// here.
static std::string buildShaderDefines()
{
    std::string d;
    d += "#define AURORA_MAX_LIGHTS " + std::to_string(AURORA_MAX_LIGHTS) + "\n";
    d += "#define AURORA_MAX_BONES " + std::to_string(AURORA_MAX_BONES) + "\n";
    d += "#define AURORA_MAX_CASCADES " + std::to_string(AURORA_MAX_CASCADES) + "\n";
    return d;
}

static std::string buildShaderHeader(GpuProgram::Type type)
{
#if defined(AURORA_GL_ANDROID) || defined(AURORA_GL_WEB)
    std::string header = "#version 300 es\n";
    header += "precision highp float;\n";
    header += "precision highp int;\n";
    if (type == GpuProgram::FRAGMENT_PROGRAM)
        header += "precision highp sampler2D;\n";
    return header;
#else
    (void)type;
    return "#version 330 core\n";
#endif
}

bool GpuProgram::compile()
{
    GLenum glType = GL_VERTEX_SHADER;
    if (mType == FRAGMENT_PROGRAM) glType = GL_FRAGMENT_SHADER;
    else if (mType == GEOMETRY_PROGRAM) glType = GL_GEOMETRY_SHADER;

    mShader = glCreateShader(glType);

    std::vector<std::string> includeStack;
    std::string resolvedSource = resolveShaderIncludes(mSource, includeStack);

    // GLSL only allows one #version, and it must be the first thing in the
    // shader. Sources that already ship their own (leading whitespace/blank
    // lines aside) are left untouched; only sources without one get the
    // platform header prepended - keeps both authoring styles working.
    size_t firstNonSpace = resolvedSource.find_first_not_of(" \t\r\n");
    bool hasOwnVersion = firstNonSpace != std::string::npos &&
        resolvedSource.compare(firstNonSpace, 8, "#version") == 0;

    // Defines must follow #version but precede any code. When the source
    // brings its own #version we splice them in after that line; otherwise
    // they ride along with the platform header.
    std::string full;
    if (hasOwnVersion)
    {
        size_t eol = resolvedSource.find('\n', firstNonSpace);
        if (eol == std::string::npos) eol = resolvedSource.size();
        else ++eol;
        full = resolvedSource.substr(0, eol) + buildShaderDefines() + resolvedSource.substr(eol);
    }
    else
    {
        full = buildShaderHeader(mType) + buildShaderDefines() + resolvedSource;
    }
    const char* src = full.c_str();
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

LinkedProgram* GpuProgramManager::linkProgram(GpuProgram* vertexProgram, GpuProgram* fragmentProgram)
{
    std::string key = vertexProgram->getName() + "|" + fragmentProgram->getName();
    auto it = mLinkedPrograms.find(key);
    if (it != mLinkedPrograms.end())
        return it->second;

    LinkedProgram* lp = new LinkedProgram();
    if (lp->link(vertexProgram, fragmentProgram))
    {
        mLinkedPrograms[key] = lp;
        return lp;
    }
    lp->release();
    delete lp;
    return nullptr;
}

LinkedProgram* GpuProgramManager::linkProgram(GpuProgram* vertexProgram, GpuProgram* geometryProgram, GpuProgram* fragmentProgram)
{
    std::string key = vertexProgram->getName() + "|" + geometryProgram->getName() + "|" + fragmentProgram->getName();
    auto it = mLinkedPrograms.find(key);
    if (it != mLinkedPrograms.end())
        return it->second;

    LinkedProgram* lp = new LinkedProgram();
    if (lp->link(vertexProgram, geometryProgram, fragmentProgram))
    {
        mLinkedPrograms[key] = lp;
        return lp;
    }
    lp->release();
    delete lp;
    return nullptr;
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

GpuProgram* GpuProgramManager::createProgramFromFile(const std::string& name, const std::string& path, GpuProgram::Type type)
{
    GpuProgram* existing = getByName(name);
    if (existing) return existing;

    std::string source = FileSystem::getSingleton().readText(path);
    if (source.empty())
    {
        Log::error("GpuProgramManager: failed to read shader source '%s' for program '%s'", path.c_str(), name.c_str());
        return nullptr;
    }
    GpuProgram* p = createProgram(name, source, type);
    if (p) p->setSourcePath(path);
    return p;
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
        it->second->release();
        delete it->second;
        mPrograms.erase(it);
    }
}

void GpuProgramManager::removeAll()
{
    for (auto& kv : mLinkedPrograms)
    {
        kv.second->release();
        delete kv.second;
    }
    mLinkedPrograms.clear();

    for (auto& kv : mPrograms)
    {
        kv.second->release();
        delete kv.second;
    }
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

void GpuProgramParameters::setNamedAutoConstant(const std::string& name, AutoConstantType type)
{
    setNamedAutoConstant(name, type, 0);
}

void GpuProgramParameters::setNamedAutoConstant(const std::string& name, AutoConstantType type, size_t index)
{
    // Replace if the same uniform was already registered as an auto constant.
    for (auto& e : mAutoConstants)
    {
        if (e.name == name)
        {
            e.type = type;
            e.index = index;
            return;
        }
    }
    mAutoConstants.push_back({name, type, index});
}

// ===========================================================================
// LinkedProgram
// ===========================================================================

LinkedProgram::LinkedProgram()
    : mProgram(0), mLinked(false)
{
}

LinkedProgram::~LinkedProgram()
{
    // GL program is freed via release(); the destructor only frees CPU memory.
}

void LinkedProgram::release()
{
    if (mProgram)
    {
        glDeleteProgram(mProgram);
        mProgram = 0;
        mLinked = false;
        mUniforms.clear();
    }
}

bool LinkedProgram::link(GpuProgram* vertexProgram, GpuProgram* fragmentProgram)
{
    if (mProgram)
    {
        glDeleteProgram(mProgram);
        mProgram = 0;
        mLinked = false;
        mUniforms.clear();
    }

    mProgram = glCreateProgram();
    glAttachShader(mProgram, vertexProgram->getShaderHandle());
    glAttachShader(mProgram, fragmentProgram->getShaderHandle());
    glLinkProgram(mProgram);

    GLint ok;
    glGetProgramiv(mProgram, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[1024];
        glGetProgramInfoLog(mProgram, 1024, nullptr, log);
        Log::error("LinkedProgram link error:\n%s", log);
        return false;
    }

    mLinked = true;
    extractUniforms();
    return true;
}

bool LinkedProgram::link(GpuProgram* vertexProgram, GpuProgram* geometryProgram, GpuProgram* fragmentProgram)
{
    if (mProgram)
    {
        glDeleteProgram(mProgram);
        mProgram = 0;
        mLinked = false;
        mUniforms.clear();
    }

    mProgram = glCreateProgram();
    glAttachShader(mProgram, vertexProgram->getShaderHandle());
    glAttachShader(mProgram, geometryProgram->getShaderHandle());
    glAttachShader(mProgram, fragmentProgram->getShaderHandle());
    glLinkProgram(mProgram);

    GLint ok;
    glGetProgramiv(mProgram, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[1024];
        glGetProgramInfoLog(mProgram, 1024, nullptr, log);
        Log::error("LinkedProgram link error:\n%s", log);
        return false;
    }

    mLinked = true;
    extractUniforms();
    return true;
}

void LinkedProgram::extractUniforms()
{
    GLint numUniforms = 0;
    glGetProgramiv(mProgram, GL_ACTIVE_UNIFORMS, &numUniforms);

    for (GLint i = 0; i < numUniforms; i++)
    {
        char name[256];
        GLsizei length = 0;
        GLint size = 0;
        GLenum type = 0;
        glGetActiveUniform(mProgram, i, 256, &length, &size, &type, name);

        std::string uniformName(name);

        // Arrays are only ever reported once, as "name[0]" with size = the
        // element count. glGetUniformLocation() still resolves "name[i]" for
        // any i individually - expand here so per-element auto/named
        // constants (e.g. an SSAO sample kernel) can be bound directly.
        if (size > 1 && uniformName.size() > 3 &&
            uniformName.compare(uniformName.size() - 3, 3, "[0]") == 0)
        {
            std::string base = uniformName.substr(0, uniformName.size() - 3);
            for (GLint elem = 0; elem < size; ++elem)
            {
                std::string elemName = base + "[" + std::to_string(elem) + "]";
                GLint loc = glGetUniformLocation(mProgram, elemName.c_str());
                if (loc >= 0)
                    mUniforms[elemName] = loc;
            }
            continue;
        }

        GLint loc = glGetUniformLocation(mProgram, name);
        if (loc >= 0)
            mUniforms[name] = loc;
    }
}

void LinkedProgram::bind() const
{
    glUseProgram(mProgram);
}

void LinkedProgram::bindParameters(const GpuProgramParameters& params)
{
    for (const auto& kv : params.getFloatConstants())
    {
        auto it = mUniforms.find(kv.first);
        if (it == mUniforms.end()) continue;

        GLint loc = it->second;
        const auto& v = kv.second;

        if      (v.size() == 1)  glUniform1f(loc, v[0]);
        else if (v.size() == 2)  glUniform2f(loc, v[0], v[1]);
        else if (v.size() == 3)  glUniform3f(loc, v[0], v[1], v[2]);
        else if (v.size() == 4)  glUniform4f(loc, v[0], v[1], v[2], v[3]);
        else if (v.size() == 16) glUniformMatrix4fv(loc, 1, GL_FALSE, v.data());
    }
}

void LinkedProgram::bindAutoConstants(const GpuProgramParameters& params, const AutoParamSource& src)
{
    for (const auto& e : params.getAutoConstants())
    {
        auto it = mUniforms.find(e.name);
        if (it == mUniforms.end()) continue;
        GLint loc = it->second;

        switch (e.type)
        {
            case ACT_WORLD_MATRIX:
                setUniformMat4(loc, src.world); break;
            case ACT_VIEW_MATRIX:
                setUniformMat4(loc, src.view); break;
            case ACT_PROJECTION_MATRIX:
                setUniformMat4(loc, src.projection); break;
            case ACT_WORLDVIEW_MATRIX:
                setUniformMat4(loc, src.view * src.world); break;
            case ACT_VIEWPROJ_MATRIX:
                setUniformMat4(loc, src.projection * src.view); break;
            case ACT_WORLDVIEWPROJ_MATRIX:
                setUniformMat4(loc, src.projection * src.view * src.world); break;
            case ACT_INVERSE_VIEW_MATRIX:
                setUniformMat4(loc, src.view.inverted()); break;
            case ACT_CAMERA_POSITION:
                setUniform3f(loc, src.cameraPosition.x, src.cameraPosition.y, src.cameraPosition.z); break;
            case ACT_TIME:
                setUniform1f(loc, src.time); break;
            case ACT_TEXTURE_VIEWPROJ_MATRIX:
                setUniformMat4(loc, src.textureViewProj); break;
            case ACT_LIGHT_COUNT:
                setUniform1i(loc, static_cast<int>(src.lightCount)); break;
            case ACT_LIGHT_POSITION:
                if (e.index < src.lightCount)
                    setUniform3f(loc, src.lights[e.index].position.x, src.lights[e.index].position.y, src.lights[e.index].position.z);
                break;
            case ACT_LIGHT_DIRECTION:
                if (e.index < src.lightCount)
                    setUniform3f(loc, src.lights[e.index].direction.x, src.lights[e.index].direction.y, src.lights[e.index].direction.z);
                break;
            case ACT_LIGHT_DIFFUSE_COLOUR:
                if (e.index < src.lightCount)
                    setUniform3f(loc, src.lights[e.index].diffuse.x, src.lights[e.index].diffuse.y, src.lights[e.index].diffuse.z);
                break;
            case ACT_LIGHT_ATTENUATION:
                if (e.index < src.lightCount)
                {
                    const LightAutoParams& lp = src.lights[e.index];
                    glUniform4f(loc, lp.range, lp.attenConstant, lp.attenLinear, lp.attenQuadratic);
                }
                break;
        }
    }
}

void LinkedProgram::setUniformMat4(GLint loc, const Mat4& m) const
{
    if (loc >= 0) glUniformMatrix4fv(loc, 1, GL_FALSE, m.x);
}

void LinkedProgram::setUniformMat4Array(GLint loc, int count, const Mat4* matrices) const
{
    if (loc >= 0 && count > 0) glUniformMatrix4fv(loc, count, GL_FALSE, matrices[0].x);
}

void LinkedProgram::setUniform3f(GLint loc, float x, float y, float z) const
{
    if (loc >= 0) glUniform3f(loc, x, y, z);
}

void LinkedProgram::setUniform1f(GLint loc, float v) const
{
    if (loc >= 0) glUniform1f(loc, v);
}

void LinkedProgram::setUniform1i(GLint loc, int v) const
{
    if (loc >= 0) glUniform1i(loc, v);
}

void LinkedProgram::setUniform2f(GLint loc, float x, float y) const
{
    if (loc >= 0) glUniform2f(loc, x, y);
}

void LinkedProgram::setUniform4f(GLint loc, float x, float y, float z, float w) const
{
    if (loc >= 0) glUniform4f(loc, x, y, z, w);
}

GLint LinkedProgram::getUniformLocation(const std::string& name) const
{
    auto it = mUniforms.find(name);
    return (it != mUniforms.end()) ? it->second : -1;
}

} // namespace Aurora
