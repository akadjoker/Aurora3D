#include "Aurora/Scene/MaterialSerializer.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Texture.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Log.h"
#include "nlohmann/json.hpp"

using Json = nlohmann::json;

namespace Aurora
{
namespace Scene
{

namespace
{

 

CullMode cullModeFromString(const std::string& s)
{
    if (s == "clockwise") return CULL_CLOCKWISE;
    if (s == "anticlockwise") return CULL_ANTICLOCKWISE;
    return CULL_NONE;
}

const char* cullModeToString(CullMode m)
{
    switch (m)
    {
        case CULL_CLOCKWISE: return "clockwise";
        case CULL_ANTICLOCKWISE: return "anticlockwise";
        default: return "none";
    }
}

CompareFunction compareFuncFromString(const std::string& s)
{
    if (s == "always_fail") return CMPF_ALWAYS_FAIL;
    if (s == "always_pass") return CMPF_ALWAYS_PASS;
    if (s == "less_equal") return CMPF_LESS_EQUAL;
    if (s == "equal") return CMPF_EQUAL;
    if (s == "not_equal") return CMPF_NOT_EQUAL;
    if (s == "greater_equal") return CMPF_GREATER_EQUAL;
    if (s == "greater") return CMPF_GREATER;
    return CMPF_LESS;
}

const char* compareFuncToString(CompareFunction f)
{
    switch (f)
    {
        case CMPF_ALWAYS_FAIL: return "always_fail";
        case CMPF_ALWAYS_PASS: return "always_pass";
        case CMPF_LESS_EQUAL: return "less_equal";
        case CMPF_EQUAL: return "equal";
        case CMPF_NOT_EQUAL: return "not_equal";
        case CMPF_GREATER_EQUAL: return "greater_equal";
        case CMPF_GREATER: return "greater";
        default: return "less";
    }
}

SceneBlendFactor blendFactorFromString(const std::string& s)
{
    if (s == "zero") return SBF_ZERO;
    if (s == "dest_colour") return SBF_DEST_COLOUR;
    if (s == "source_colour") return SBF_SOURCE_COLOUR;
    if (s == "one_minus_dest_colour") return SBF_ONE_MINUS_DEST_COLOUR;
    if (s == "one_minus_source_colour") return SBF_ONE_MINUS_SOURCE_COLOUR;
    if (s == "dest_alpha") return SBF_DEST_ALPHA;
    if (s == "one_minus_dest_alpha") return SBF_ONE_MINUS_DEST_ALPHA;
    if (s == "source_alpha") return SBF_SOURCE_ALPHA;
    if (s == "one_minus_source_alpha") return SBF_ONE_MINUS_SOURCE_ALPHA;
    return SBF_ONE;
}

const char* blendFactorToString(SceneBlendFactor f)
{
    switch (f)
    {
        case SBF_ZERO: return "zero";
        case SBF_DEST_COLOUR: return "dest_colour";
        case SBF_SOURCE_COLOUR: return "source_colour";
        case SBF_ONE_MINUS_DEST_COLOUR: return "one_minus_dest_colour";
        case SBF_ONE_MINUS_SOURCE_COLOUR: return "one_minus_source_colour";
        case SBF_DEST_ALPHA: return "dest_alpha";
        case SBF_ONE_MINUS_DEST_ALPHA: return "one_minus_dest_alpha";
        case SBF_SOURCE_ALPHA: return "source_alpha";
        case SBF_ONE_MINUS_SOURCE_ALPHA: return "one_minus_source_alpha";
        default: return "one";
    }
}

AutoConstantType autoConstantFromString(const std::string& s)
{
    if (s == "view_matrix") return ACT_VIEW_MATRIX;
    if (s == "projection_matrix") return ACT_PROJECTION_MATRIX;
    if (s == "worldview_matrix") return ACT_WORLDVIEW_MATRIX;
    if (s == "viewproj_matrix") return ACT_VIEWPROJ_MATRIX;
    if (s == "worldviewproj_matrix") return ACT_WORLDVIEWPROJ_MATRIX;
    if (s == "inverse_view_matrix") return ACT_INVERSE_VIEW_MATRIX;
    if (s == "camera_position") return ACT_CAMERA_POSITION;
    if (s == "time") return ACT_TIME;
    if (s == "texture_viewproj_matrix") return ACT_TEXTURE_VIEWPROJ_MATRIX;
    if (s == "light_count") return ACT_LIGHT_COUNT;
    if (s == "light_position") return ACT_LIGHT_POSITION;
    if (s == "light_direction") return ACT_LIGHT_DIRECTION;
    if (s == "light_diffuse_colour") return ACT_LIGHT_DIFFUSE_COLOUR;
    if (s == "light_attenuation") return ACT_LIGHT_ATTENUATION;
    return ACT_WORLD_MATRIX;
}

const char* autoConstantToString(AutoConstantType t)
{
    switch (t)
    {
        case ACT_VIEW_MATRIX: return "view_matrix";
        case ACT_PROJECTION_MATRIX: return "projection_matrix";
        case ACT_WORLDVIEW_MATRIX: return "worldview_matrix";
        case ACT_VIEWPROJ_MATRIX: return "viewproj_matrix";
        case ACT_WORLDVIEWPROJ_MATRIX: return "worldviewproj_matrix";
        case ACT_INVERSE_VIEW_MATRIX: return "inverse_view_matrix";
        case ACT_CAMERA_POSITION: return "camera_position";
        case ACT_TIME: return "time";
        case ACT_TEXTURE_VIEWPROJ_MATRIX: return "texture_viewproj_matrix";
        case ACT_LIGHT_COUNT: return "light_count";
        case ACT_LIGHT_POSITION: return "light_position";
        case ACT_LIGHT_DIRECTION: return "light_direction";
        case ACT_LIGHT_DIFFUSE_COLOUR: return "light_diffuse_colour";
        case ACT_LIGHT_ATTENUATION: return "light_attenuation";
        default: return "world_matrix";
    }
}

bool parseTechniqueScheme(const std::string& value, Technique::Scheme& out)
{
    if (value == "default") { out = Technique::SCHEME_DEFAULT; return true; }
    if (value == "forward") { out = Technique::SCHEME_FORWARD; return true; }
    if (value == "gbuffer" || value == "deferred") { out = Technique::SCHEME_GBUFFER; return true; }
    if (value == "depth_only" || value == "depth") { out = Technique::SCHEME_DEPTH_ONLY; return true; }
    if (value == "shadow") { out = Technique::SCHEME_SHADOW; return true; }
    if (value == "picking") { out = Technique::SCHEME_PICKING; return true; }
    return false;
}

const char* techniqueSchemeToString(Technique::Scheme scheme)
{
    switch (scheme)
    {
        case Technique::SCHEME_FORWARD: return "forward";
        case Technique::SCHEME_GBUFFER: return "gbuffer";
        case Technique::SCHEME_DEPTH_ONLY: return "depth_only";
        case Technique::SCHEME_SHADOW: return "shadow";
        case Technique::SCHEME_PICKING: return "picking";
        default: return "default";
    }
}
 
std::string resolveProgram(const Json& in, GpuProgram::Type type)
{
    std::string name = in.value("name", std::string());
    std::string file = in.value("file", std::string());
    if (name.empty() || file.empty())
    {
        Log::error("MaterialSerializer: program entry needs both 'name' and 'file'");
        return std::string();
    }
    if (!GpuProgramManager::getSingleton().createProgramFromFile(name, file, type))
        return std::string();
    return name;
}

void writeProgram(Json& out, const std::string& name, const std::string& file)
{
    out["name"] = name;
    out["file"] = file;
}

bool loadPass(Technique* technique, const Json& pj)
{
    if (!technique) return false;
    Pass* pass = technique->createPass();

    if (!pj.contains("vertex_program") || !pj.contains("fragment_program"))
    {
        Log::error("MaterialSerializer: pass is missing vertex_program/fragment_program");
        return false;
    }

    std::string vsName = resolveProgram(pj["vertex_program"], GpuProgram::VERTEX_PROGRAM);
    std::string fsName = resolveProgram(pj["fragment_program"], GpuProgram::FRAGMENT_PROGRAM);
    if (vsName.empty() || fsName.empty())
        return false;
    pass->setVertexProgram(vsName);
    pass->setFragmentProgram(fsName);

    pass->setDepthWrite(pj.value("depth_write", true));
    pass->setDepthCheck(pj.value("depth_check", true));
    pass->setDepthFunc(compareFuncFromString(pj.value("depth_func", std::string("less"))));
    pass->setCullingMode(cullModeFromString(pj.value("cull_mode", std::string("none"))));
    pass->setSupportsInstancing(pj.value("instancing", false));

    if (pj.contains("depth_bias"))
    {
        const Json& db = pj["depth_bias"];
        pass->setDepthBias(db.value("factor", 0.0f), db.value("units", 0.0f));
    }

    if (pj.contains("blend"))
    {
        const Json& b = pj["blend"];
        SceneBlendFactor src = blendFactorFromString(b.value("src", std::string("one")));
        SceneBlendFactor dst = blendFactorFromString(b.value("dst", std::string("zero")));
        pass->setSceneBlending(src, dst);
    }

    if (pj.contains("textures") && pj["textures"].is_array())
    {
        for (const auto& tj : pj["textures"])
        {
            unsigned short unit = tj.value("unit", (unsigned short)0);
            std::string sampler = tj.value("sampler", std::string());
            std::string file = tj.value("file", std::string());
            if (sampler.empty() || file.empty())
            {
                Log::error("MaterialSerializer: texture unit needs 'sampler' and 'file'");
                continue;
            }
            // Texture name = file path: stable, unique, and lets every
            // material referencing the same image share one Texture.
            Texture* tex = TextureManager::getSingleton().getByName(file);
            if (!tex)
            {
                tex = TextureManager::getSingleton().createManual(file);
                if (!tex->loadFromFile(file))
                    Log::error("MaterialSerializer: failed to load texture '%s'", file.c_str());
            }
            pass->addTextureUnit(unit, tex, sampler);
        }
    }

    if (pj.contains("vertex_auto_constants") && pj["vertex_auto_constants"].is_array())
    {
        for (const auto& aj : pj["vertex_auto_constants"])
        {
            std::string name = aj.value("name", std::string());
            AutoConstantType type = autoConstantFromString(aj.value("type", std::string("world_matrix")));
            if (aj.contains("index"))
                pass->getVertexProgramParameters()->setNamedAutoConstant(name, type, aj["index"].get<size_t>());
            else
                pass->getVertexProgramParameters()->setNamedAutoConstant(name, type);
        }
    }

    if (pj.contains("fragment_auto_constants") && pj["fragment_auto_constants"].is_array())
    {
        for (const auto& aj : pj["fragment_auto_constants"])
        {
            std::string name = aj.value("name", std::string());
            AutoConstantType type = autoConstantFromString(aj.value("type", std::string("world_matrix")));
            if (aj.contains("index"))
                pass->getFragmentProgramParameters()->setNamedAutoConstant(name, type, aj["index"].get<size_t>());
            else
                pass->getFragmentProgramParameters()->setNamedAutoConstant(name, type);
        }
    }

    auto readNamedConstants = [](const Json& obj, GpuProgramParameters* params)
    {
        for (auto it = obj.begin(); it != obj.end(); ++it)
        {
            const Json& v = it.value();
            if (!v.is_array()) continue;
            std::vector<float> values;
            for (const auto& f : v) values.push_back(f.get<float>());
            if (values.size() == 1)
                params->setNamedConstant(it.key(), values[0]);
            else if (values.size() == 3)
                params->setNamedConstant(it.key(), values[0], values[1], values[2]);
            else if (!values.empty())
                params->setNamedConstant(it.key(), values.data(), values.size());
        }
    };

    if (pj.contains("vertex_constants") && pj["vertex_constants"].is_object())
        readNamedConstants(pj["vertex_constants"], pass->getVertexProgramParameters());

    if (pj.contains("fragment_constants") && pj["fragment_constants"].is_object())
        readNamedConstants(pj["fragment_constants"], pass->getFragmentProgramParameters());

    return true;
}

void writePass(Pass* pass, Json& pj)
{
    // Looked up by name via GpuProgramManager (always registered by the
    // time a pass has a name at all) rather than pass->getVertexProgram(),
    // which stays null until the pass's first render (see
    // Pass::createGpuProgram()) - this way save() works right after load().
    GpuProgram* vs = GpuProgramManager::getSingleton().getByName(pass->getVertexProgramName());
    GpuProgram* fs = GpuProgramManager::getSingleton().getByName(pass->getFragmentProgramName());
    writeProgram(pj["vertex_program"], pass->getVertexProgramName(), vs ? vs->getSourcePath() : std::string());
    writeProgram(pj["fragment_program"], pass->getFragmentProgramName(), fs ? fs->getSourcePath() : std::string());

    pj["depth_write"] = pass->getDepthWrite();
    pj["depth_check"] = pass->getDepthCheck();
    pj["depth_func"] = compareFuncToString(pass->getDepthFunc());
    pj["cull_mode"] = cullModeToString(pass->getCullingMode());
    pj["instancing"] = pass->getSupportsInstancing();

    if (pass->getDepthBiasEnabled())
    {
        pj["depth_bias"]["factor"] = pass->getDepthBiasFactor();
        pj["depth_bias"]["units"] = pass->getDepthBiasUnits();
    }

    if (pass->getBlendEnabled())
    {
        pj["blend"]["src"] = blendFactorToString(pass->getBlendSrc());
        pj["blend"]["dst"] = blendFactorToString(pass->getBlendDst());
    }

    Json textures = Json::array();
    for (const PassTextureUnit& tu : pass->getTextureUnits())
    {
        Json tj;
        tj["unit"] = tu.unit;
        tj["sampler"] = tu.samplerName;
        // Texture name doubles as its source file path (see loadPass()).
        tj["file"] = tu.texture ? tu.texture->getName() : std::string();
        textures.push_back(tj);
    }
    pj["textures"] = textures;

    auto writeAutoConstants = [](GpuProgramParameters* params, Json& out)
    {
        Json arr = Json::array();
        for (const GpuProgramParameters::AutoConstantEntry& e : params->getAutoConstants())
        {
            Json aj;
            aj["name"] = e.name;
            aj["type"] = autoConstantToString(e.type);
            if (e.type == ACT_LIGHT_POSITION || e.type == ACT_LIGHT_DIRECTION ||
                e.type == ACT_LIGHT_DIFFUSE_COLOUR || e.type == ACT_LIGHT_ATTENUATION)
                aj["index"] = e.index;
            arr.push_back(aj);
        }
        out = arr;
    };

    auto writeNamedConstants = [](GpuProgramParameters* params, Json& out)
    {
        Json obj = Json::object();
        for (const auto& kv : params->getFloatConstants())
            obj[kv.first] = kv.second;
        out = obj;
    };

    writeAutoConstants(pass->getVertexProgramParameters(), pj["vertex_auto_constants"]);
    writeAutoConstants(pass->getFragmentProgramParameters(), pj["fragment_auto_constants"]);
    writeNamedConstants(pass->getVertexProgramParameters(), pj["vertex_constants"]);
    writeNamedConstants(pass->getFragmentProgramParameters(), pj["fragment_constants"]);
}

Json writeMaterialDefinition(const Material& material)
{
    Json root;
    root["name"] = material.getName();
    root["cast_shadows"] = material.getCastShadows();
    root["receive_shadows"] = material.getReceiveShadows();
    Json techniques = Json::array();
    for (Technique* technique : material.getTechniques())
    {
        if (!technique) continue;
        Json tj;
        tj["scheme"] = techniqueSchemeToString(technique->getScheme());
        if (!technique->getName().empty()) tj["name"] = technique->getName();
        tj["passes"] = Json::array();
        for (Pass* pass : technique->getPasses())
        {
            Json pj;
            writePass(pass, pj);
            tj["passes"].push_back(pj);
        }
        techniques.push_back(tj);
    }
    root["techniques"] = techniques;
    return root;
}

Material* loadMaterialDefinition(const Json& root, const std::string& source)
{
    const std::string name = root.value("name", std::string());
    if (name.empty())
    {
        Log::error("MaterialSerializer: material in '%s' has no name", source.c_str());
        return nullptr;
    }
    Material* existing = MaterialManager::getSingleton().getByName(name);
    // A library is authoritative for its slots. Replace an older in-memory
    // definition instead of silently keeping stale techniques or textures.
    if (existing) MaterialManager::getSingleton().remove(name);

    if (!root.contains("techniques") || !root["techniques"].is_array() ||
        root["techniques"].empty())
    {
        Log::error("MaterialSerializer: material '%s' in '%s' has no techniques",
                   name.c_str(), source.c_str());
        return nullptr;
    }

    Material* material = MaterialManager::getSingleton().create(name);
    material->setCastShadows(root.value("cast_shadows", true));
    material->setReceiveShadows(root.value("receive_shadows", true));
    for (const auto& tj : root["techniques"])
    {
        if (!tj.contains("passes") || !tj["passes"].is_array() || tj["passes"].empty())
        {
            MaterialManager::getSingleton().remove(name);
            return nullptr;
        }
        Technique::Scheme scheme;
        const std::string schemeName = tj.value("scheme", std::string("default"));
        if (!parseTechniqueScheme(schemeName, scheme) || material->getTechnique(scheme, false))
        {
            MaterialManager::getSingleton().remove(name);
            return nullptr;
        }
        Technique* technique = material->createTechnique(scheme, tj.value("name", std::string()));
        for (const auto& pj : tj["passes"])
        {
            if (!loadPass(technique, pj))
            {
                MaterialManager::getSingleton().remove(name);
                return nullptr;
            }
        }
    }
    return material;
}

} // namespace

Material* MaterialSerializer::load(const std::string& path)
{
    std::string text = FileSystem::getSingleton().readText(path);
    if (text.empty())
    {
        Log::error("MaterialSerializer: failed to read '%s'", path.c_str());
        return nullptr;
    }

    Json root;
    try
    {
        root = Json::parse(text);
    }
    catch (const std::exception& e)
    {
        Log::error("MaterialSerializer: failed to parse '%s': %s", path.c_str(), e.what());
        return nullptr;
    }

    std::string name = root.value("name", std::string());
    if (name.empty())
    {
        Log::error("MaterialSerializer: '%s' has no 'name'", path.c_str());
        return nullptr;
    }

    Material* existing = MaterialManager::getSingleton().getByName(name);
    if (existing) return existing;

    Material* mat = MaterialManager::getSingleton().create(name);
    mat->setCastShadows(root.value("cast_shadows", true));
    mat->setReceiveShadows(root.value("receive_shadows", true));
    // A new-format material contains one or more schemed techniques. Legacy
    // scene materials with top-level passes are migrated to Forward.
    if (root.contains("techniques") && root["techniques"].is_array())
    {
        if (root["techniques"].empty())
        {
            Log::error("MaterialSerializer: '%s' has no techniques", path.c_str());
            MaterialManager::getSingleton().remove(name);
            return nullptr;
        }

        for (const auto& tj : root["techniques"])
        {
            if (!tj.is_object() || !tj.contains("passes") ||
                !tj["passes"].is_array() || tj["passes"].empty())
            {
                Log::error("MaterialSerializer: technique in '%s' has no passes", path.c_str());
                MaterialManager::getSingleton().remove(name);
                return nullptr;
            }

            const std::string schemeName = tj.value("scheme", std::string("default"));
            Technique::Scheme scheme = Technique::SCHEME_DEFAULT;
            if (!parseTechniqueScheme(schemeName, scheme))
            {
                Log::error("MaterialSerializer: unknown technique scheme '%s' in '%s'",
                           schemeName.c_str(), path.c_str());
                MaterialManager::getSingleton().remove(name);
                return nullptr;
            }
            if (mat->getTechnique(scheme, false))
            {
                Log::error("MaterialSerializer: duplicate technique scheme '%s' in '%s'",
                           schemeName.c_str(), path.c_str());
                MaterialManager::getSingleton().remove(name);
                return nullptr;
            }

            Technique* technique = mat->createTechnique(
                scheme, tj.value("name", std::string()));
            for (const auto& pj : tj["passes"])
            {
                if (!loadPass(technique, pj))
                {
                    MaterialManager::getSingleton().remove(name);
                    return nullptr;
                }
            }
        }
    }
    else
    {
        if (!root.contains("passes") || !root["passes"].is_array() || root["passes"].empty())
        {
            Log::error("MaterialSerializer: '%s' has no passes", path.c_str());
            MaterialManager::getSingleton().remove(name);
            return nullptr;
        }

        Technique* technique = mat->createTechnique(Technique::SCHEME_FORWARD);
        for (const auto& pj : root["passes"])
        {
            if (!loadPass(technique, pj))
            {
                MaterialManager::getSingleton().remove(name);
                return nullptr;
            }
        }
    }

    return mat;
}

bool MaterialSerializer::save(const Material& material, const std::string& path)
{
    Json root;
    root["name"] = material.getName();
    root["cast_shadows"] = material.getCastShadows();
    root["receive_shadows"] = material.getReceiveShadows();

    const std::vector<Technique*>& techniques = material.getTechniques();
    const bool legacyShape = techniques.size() == 1 && techniques.front() &&
        techniques.front()->getScheme() == Technique::SCHEME_FORWARD &&
        techniques.front()->getName().empty();

    if (legacyShape)
    {
        Json passes = Json::array();
        for (Pass* pass : techniques.front()->getPasses())
        {
            Json pj;
            writePass(pass, pj);
            passes.push_back(pj);
        }
        root["passes"] = passes;
    }
    else
    {
        Json serializedTechniques = Json::array();
        for (Technique* technique : techniques)
        {
            if (!technique) continue;
            Json tj;
            tj["scheme"] = techniqueSchemeToString(technique->getScheme());
            if (!technique->getName().empty()) tj["name"] = technique->getName();

            Json passes = Json::array();
            for (Pass* pass : technique->getPasses())
            {
                Json pj;
                writePass(pass, pj);
                passes.push_back(pj);
            }
            tj["passes"] = passes;
            serializedTechniques.push_back(tj);
        }
        root["techniques"] = serializedTechniques;
    }

    std::string text = root.dump(2);
    if (!FileSystem::getSingleton().writeText(path, text))
    {
        Log::error("MaterialSerializer: failed to write '%s'", path.c_str());
        return false;
    }
    return true;
}

bool MaterialSerializer::saveLibrary(const std::map<std::string, Material*>& materials,
                                     const std::string& path)
{
    Json root;
    root["version"] = 1;
    root["materials"] = Json::array();
    for (const auto& binding : materials)
    {
        if (!binding.second) continue;
        Json entry;
        entry["slot"] = binding.first;
        entry["material"] = writeMaterialDefinition(*binding.second);
        root["materials"].push_back(entry);
    }
    if (root["materials"].empty())
    {
        Log::error("MaterialSerializer: refusing to write empty library '%s'", path.c_str());
        return false;
    }
    if (!FileSystem::getSingleton().writeText(path, root.dump(2)))
    {
        Log::error("MaterialSerializer: failed to write library '%s'", path.c_str());
        return false;
    }
    return true;
}

bool MaterialSerializer::loadLibrary(const std::string& path,
                                     std::map<std::string, Material*>& outMaterials)
{
    const std::string text = FileSystem::getSingleton().readText(path);
    if (text.empty()) return false;
    Json root;
    try { root = Json::parse(text); }
    catch (const std::exception& e)
    {
        Log::error("MaterialSerializer: failed to parse library '%s': %s", path.c_str(), e.what());
        return false;
    }
    if (!root.contains("materials") || !root["materials"].is_array()) return false;

    std::map<std::string, Material*> loaded;
    for (const auto& entry : root["materials"])
    {
        const std::string slot = entry.value("slot", std::string());
        if (slot.empty() || !entry.contains("material")) return false;
        Material* material = loadMaterialDefinition(entry["material"], path);
        if (!material) return false;
        loaded[slot] = material;
    }
    if (loaded.empty()) return false;
    outMaterials.swap(loaded);
    return true;
}

bool MaterialSerializer::loadSimpleLibrary(const std::string& path)
{
    // The materials register themselves in MaterialManager by name; the map
    // is only of interest to callers doing slot matching.
    std::map<std::string, Material*> ignored;
    return loadSimpleLibrary(path, ignored);
}

bool MaterialSerializer::loadSimpleLibrary(const std::string& path, std::map<std::string, Material*>& outMaterials)
{
    const std::string text = FileSystem::getSingleton().readText(path);
    if (text.empty()) return false;
    Json root;
    try { root = Json::parse(text); }
    catch (const std::exception& e)
    {
        Log::error("MaterialSerializer: failed to parse '%s': %s", path.c_str(), e.what());
        return false;
    }
    if (!root.contains("materials") || !root["materials"].is_array())
    {
        Log::error("MaterialSerializer: '%s' has no 'materials' array", path.c_str());
        return false;
    }

    auto readVec3 = [](const Json& arr, const Vec3& fallback) -> Vec3
    {
        if (!arr.is_array() || arr.size() != 3) return fallback;
        return Vec3(arr[0].get<float>(), arr[1].get<float>(), arr[2].get<float>());
    };

    std::map<std::string, Material*> loaded;
    for (const auto& entry : root["materials"])
    {
        const std::string name = entry.value("name", std::string());
        if (name.empty())
        {
            Log::error("MaterialSerializer: material in '%s' has no 'name'", path.c_str());
            return false;
        }
        // No "program" here on purpose: a material describes a surface, it
        // does not choose a shader (see engine.plan, "THE ARCHITECTURE").
        // The renderer's standard surface program draws it, adapting to
        // skinning/shadows/lightmap/unlit from mesh capabilities and scene
        // context. A stale "program" key in an old file is ignored with a
        // warning rather than silently honoured.
        if (entry.contains("program"))
            Log::warning("MaterialSerializer: material '%s' in '%s' still has a 'program' key - "
                         "ignored; the renderer chooses the shader now", name.c_str(), path.c_str());

        Material* material = MaterialManager::getSingleton().createSurface(name);
        if (!material)
            return false;

        Technique* technique = material->getTechnique();
        Pass* pass = (technique && !technique->getPasses().empty()) ? technique->getPasses().front() : nullptr;
        if (!pass)
        {
            Log::error("MaterialSerializer: material '%s' in '%s' got no pass from its program", name.c_str(), path.c_str());
            MaterialManager::getSingleton().remove(name);
            return false;
        }

        // No "ambient": ambient light belongs to the Scene and is the same for
        // every surface (Scene::setAmbientColour -> uAmbient). A per-material
        // ambient was already dead - RenderSystem overwrote it with the scene
        // value on every draw.
        if (entry.contains("ambient"))
            Log::warning("MaterialSerializer: material '%s' in '%s' still has an 'ambient' key - "
                         "ignored; ambient is the Scene's", name.c_str(), path.c_str());
        if (entry.contains("diffuse")) pass->setDiffuse(readVec3(entry["diffuse"], pass->getDiffuse()));
        if (entry.contains("emissive")) pass->setEmissive(readVec3(entry["emissive"], pass->getEmissive()));
        // PBR constants - optional; Pass's defaults already describe a matte
        // non-metal surface, which is what an ambient/diffuse-only material means.
        if (entry.contains("metallic")) pass->setMetallic(entry["metallic"].get<float>());
        if (entry.contains("roughness")) pass->setRoughness(entry["roughness"].get<float>());
        if (entry.contains("ao")) pass->setAmbientOcclusion(entry["ao"].get<float>());

        if (entry.contains("texture_units") && entry["texture_units"].is_array())
        {
            unsigned short unit = 0;
            for (const auto& tuj : entry["texture_units"])
            {
                const std::string file = tuj.value("texture", std::string());
                if (file.empty())
                {
                    Log::error("MaterialSerializer: texture_unit in material '%s' has no 'texture'", name.c_str());
                    continue;
                }
                Texture* tex = TextureManager::getSingleton().getByName(file);
                if (!tex)
                {
                    tex = TextureManager::getSingleton().createManual(file);
                    if (!tex->loadFromFile(file))
                    {
                        Log::error("MaterialSerializer: failed to load texture '%s' (material '%s')", file.c_str(), name.c_str());
                        ++unit;
                        continue;
                    }
                }
                if (tuj.contains("address_mode"))
                {
                    const std::string am = tuj.value("address_mode", std::string("wrap"));
                    tex->setAddressMode(am == "mirror" ? TAM_MIRROR : am == "clamp" ? TAM_CLAMP : TAM_WRAP);
                }
                // Fixed sampler names, chosen by which UV set the unit uses -
                // Ogre's own "tex_coord_set" vocabulary, so the material still
                // never names a uniform. UV0 is the base colour layer; UV1 is
                // a baked lightmap with its own unwrap (see RomanBath.material,
                // where every surface pairs a tiling texture with a lightmap).
                const int coordSet = tuj.value("tex_coord_set", 0);
                const char* samplerName = (coordSet == 1) ? "uLightmapTex" : "uColorTex";
                if (coordSet != 0 && coordSet != 1)
                    Log::error("MaterialSerializer: material '%s' uses tex_coord_set %d - only 0 and 1 are mapped, treating as 0",
                               name.c_str(), coordSet);
                pass->addTextureUnit(unit, tex, samplerName);
                if (tuj.contains("scale") && tuj["scale"].is_array() && tuj["scale"].size() == 2)
                    pass->setTextureUnitScale(unit, tuj["scale"][0].get<float>(), tuj["scale"][1].get<float>());
                ++unit;
            }
        }

        loaded[name] = material;
    }
    if (loaded.empty()) return false;
    outMaterials.swap(loaded);
    return true;
}

} // namespace Scene
} // namespace Aurora
