#include "Aurora/Scene/MaterialSerializer.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Texture.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Log.h"
#include "nlohmann/json.hpp"
#include <cstdio>

using Json = nlohmann::json;

namespace Aurora
{
namespace Scene
{

namespace
{

// O que uma textura E ("role") e o sampler onde entra. A tabela e a unica
// definicao desta correspondencia, nos dois sentidos: um material autorado
// nomeia o role, uma biblioteca gravada pelo motor so guarda o sampler.
const struct { const char* role; const char* sampler; } kRoles[] = {
    { "albedo",             "uColorTex" },
    { "diffuse",            "uColorTex" },   // sinonimo
    { "normal",             "uNormalTex" },
    { "metallic_roughness", "uMetallicRoughnessTex" },
    { "specular",           "uSpecularTex" },
    { "ao",                 "uAOTex" },
    { "emissive",           "uEmissiveTex" },
    { "lightmap",           "uLightmapTex" },
    { "detail",             "uDetailTex" },
};

// Definida mais abaixo, junto ao unico sitio que a usava. Qualquer caminho de
// leitura precisa dela: os passes gravados referenciam programas por nome.
void ensureDefaultProgramCatalog();

std::string roleForSampler(const std::string& sampler)
{
    for (const auto& r : kRoles)
        if (sampler == r.sampler) return r.role;
    return std::string();
}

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
    pass->setAlphaTest(pj.value("alpha_test", 0.0f));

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

    // Espelha writePassDefinition(): estes valores nao sao uniforms do
    // ficheiro, sao estado do Pass que a RenderSystem le a cada draw.
    auto readVec3 = [](const Json& j, const Vec3& fallback) -> Vec3
    {
        if (!j.is_array() || j.size() < 3) return fallback;
        return Vec3(j[0].get<float>(), j[1].get<float>(), j[2].get<float>());
    };
    if (pj.contains("ambient"))  pass->setAmbient(readVec3(pj["ambient"], pass->getAmbient()));
    if (pj.contains("diffuse"))  pass->setDiffuse(readVec3(pj["diffuse"], pass->getDiffuse()));
    if (pj.contains("emissive")) pass->setEmissive(readVec3(pj["emissive"], pass->getEmissive()));
    pass->setMetallic(pj.value("metallic", pass->getMetallic()));
    pass->setRoughness(pj.value("roughness", pass->getRoughness()));
    pass->setAmbientOcclusion(pj.value("ao", pass->getAmbientOcclusion()));

    if (pj.contains("textures") && pj["textures"].is_array())
    {
        for (const auto& tj : pj["textures"])
        {
            unsigned short unit = tj.value("unit", (unsigned short)0);
            std::string sampler = tj.value("sampler", std::string());
            std::string file = tj.value("file", std::string());
            if (sampler.empty())
            {
                Log::error("MaterialSerializer: texture unit needs 'sampler'");
                continue;
            }
            if (file.empty() && !tj.contains("frames"))
            {
                Log::error("MaterialSerializer: texture unit '%s' needs 'file' or 'frames'", sampler.c_str());
                continue;
            }
            // O role decide se a textura e cor autorada (converte-se de sRGB)
            // ou dados (normais, metallic/roughness, AO - ficam lineares). Uma
            // biblioteca gravada pelo motor tem o role explicito; as antigas so
            // tem o sampler, e dai infere-se o mesmo.
            std::string role = tj.value("role", std::string());
            if (role.empty())
                role = roleForSampler(sampler);
            const bool isColour = (role == "albedo" || role == "diffuse" ||
                                   role == "emissive" || role == "lightmap" ||
                                   role == "detail");

            // Texture name = file path: stable, unique, and lets every
            // material referencing the same image share one Texture.
            auto acquire = [&](const std::string& path) -> Texture*
            {
                Texture* t = TextureManager::getSingleton().getByName(path);
                if (!t)
                {
                    t = TextureManager::getSingleton().createManual(path);
                    if (!t->loadFromFile(path, isColour))
                        Log::error("MaterialSerializer: failed to load texture '%s'", path.c_str());
                }
                if (tj.contains("address_mode"))
                {
                    const std::string am = tj.value("address_mode", std::string("wrap"));
                    t->setAddressMode(am == "mirror" ? TAM_MIRROR : am == "clamp" ? TAM_CLAMP : TAM_WRAP);
                }
                return t;
            };

            std::vector<Texture*> frames;
            if (tj.contains("frames") && tj["frames"].is_array())
                for (const auto& fj : tj["frames"])
                    frames.push_back(acquire(fj.get<std::string>()));

            Texture* tex = frames.empty() ? acquire(file) : frames.front();
            pass->addTextureUnit(unit, tex, sampler);
            if (!frames.empty())
                pass->setTextureUnitAnimated(unit, frames, tj.value("fps", 0.0f));
            if (tj.contains("scale") && tj["scale"].is_array() && tj["scale"].size() >= 2)
                pass->setTextureUnitScale(unit, tj["scale"][0].get<float>(), tj["scale"][1].get<float>());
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
    // Sem isto as folhas e correntes do Sponza voltavam a opacas ao serem
    // relidas de um .mcf: o recorte vive so no material, nao na geometria.
    if (pass->getAlphaTest() > 0.0f)
        pj["alpha_test"] = pass->getAlphaTest();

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

    // A aparencia da superficie. Isto nao vive em nenhum uniform do ficheiro -
    // a RenderSystem le-o do Pass a cada draw - por isso se nao for gravado
    // aqui perde-se por completo, e o material relido saia branco, sem metal
    // e totalmente rugoso.
    pj["ambient"] = Json::array({ pass->getAmbient().x, pass->getAmbient().y, pass->getAmbient().z });
    pj["diffuse"] = Json::array({ pass->getDiffuse().x, pass->getDiffuse().y, pass->getDiffuse().z });
    pj["emissive"] = Json::array({ pass->getEmissive().x, pass->getEmissive().y, pass->getEmissive().z });
    pj["metallic"] = pass->getMetallic();
    pj["roughness"] = pass->getRoughness();
    pj["ao"] = pass->getAmbientOcclusion();

    Json textures = Json::array();
    for (const PassTextureUnit& tu : pass->getTextureUnits())
    {
        Json tj;
        tj["unit"] = tu.unit;
        tj["sampler"] = tu.samplerName;
        // Redundante com o sampler, mas e o role que decide sRGB na leitura -
        // grava-lo deixa o ficheiro auto-explicativo em vez de depender da
        // inferencia inversa.
        const std::string role = roleForSampler(tu.samplerName);
        if (!role.empty())
            tj["role"] = role;
        // Texture name doubles as its source file path (see loadPass()).
        tj["file"] = tu.texture ? tu.texture->getName() : std::string();
        if (tu.scaleX != 1.0f || tu.scaleY != 1.0f)
            tj["scale"] = Json::array({ tu.scaleX, tu.scaleY });
        // O address mode e estado da Texture, nao do Pass, e uma textura
        // recarregada nasce em WRAP - um lightmap em CLAMP voltava a repetir.
        const Texture* addressSource = tu.texture ? tu.texture
                                                  : (tu.frames.empty() ? nullptr : tu.frames.front());
        if (addressSource && addressSource->getAddressMode() != TAM_WRAP)
            tj["address_mode"] = addressSource->getAddressMode() == TAM_CLAMP ? "clamp" : "mirror";
        // Uma unidade animada tem os frames e nao uma textura unica; gravar so
        // o 'file' perdia a animacao (e ficava vazio, porque tu.texture e nulo).
        if (!tu.frames.empty() && tu.fps > 0.0f)
        {
            Json frames = Json::array();
            for (const Texture* frame : tu.frames)
                if (frame) frames.push_back(frame->getName());
            tj["frames"] = frames;
            tj["fps"] = tu.fps;
        }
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

bool MaterialSerializer::loadMeshLibrary(const std::string& path,
                                         std::map<std::string, Material*>& outMaterials)
{
    const std::string text = FileSystem::getSingleton().readText(path);
    if (text.empty())
    {
        Log::error("MaterialSerializer: cannot read library '%s'", path.c_str());
        return false;
    }
    Json root;
    try { root = Json::parse(text); }
    catch (const std::exception& e)
    {
        Log::error("MaterialSerializer: failed to parse library '%s': %s", path.c_str(), e.what());
        return false;
    }

    // As duas formas distinguem-se pela primeira entrada: a que o motor grava
    // e um par slot/material, a autorada tem a aparencia directa com "name".
    bool engineWritten = false;
    if (root.contains("materials") && root["materials"].is_array() && !root["materials"].empty())
    {
        const Json& first = root["materials"][0];
        engineWritten = first.contains("slot") && first.contains("material");
    }

    return engineWritten ? loadLibrary(path, outMaterials)
                         : loadSimpleLibrary(path, outMaterials);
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

    // Os passes gravados nomeiam programas do catalogo; sem ele, todo o
    // material relido de um .mcf falhava com "unregistered program kind".
    ensureDefaultProgramCatalog();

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

bool MaterialSerializer::loadProgramCatalog(const std::string& path)
{
    ByteArray data = FileSystem::getSingleton().readBinary(path);
    if (data.size() == 0)
    {
        Log::error("MaterialSerializer: could not read program catalog '%s'", path.c_str());
        return false;
    }

    Json root;
    try { root = Json::parse(std::string(reinterpret_cast<const char*>(data.data()), data.size())); }
    catch (const std::exception& e)
    {
        Log::error("MaterialSerializer: '%s' is not valid JSON - %s", path.c_str(), e.what());
        return false;
    }
    if (!root.contains("programs") || !root["programs"].is_array())
    {
        Log::error("MaterialSerializer: '%s' has no 'programs' array", path.c_str());
        return false;
    }

    auto readFloats = [](const Json& v, std::vector<float>& out) {
        if (v.is_number()) out.push_back(v.get<float>());
        else if (v.is_array()) for (const auto& e : v) if (e.is_number()) out.push_back(e.get<float>());
    };

    int count = 0;
    for (const auto& entry : root["programs"])
    {
        const std::string name = entry.value("name", std::string());
        const std::string vert = entry.value("vertex", std::string());
        const std::string frag = entry.value("fragment", std::string());
        if (name.empty() || vert.empty() || frag.empty())
        {
            Log::error("MaterialSerializer: program entry in '%s' needs 'name', 'vertex' and 'fragment'",
                       path.c_str());
            continue;
        }

        std::unordered_map<std::string, std::vector<float>> params;
        if (entry.contains("params") && entry["params"].is_object())
            for (auto it = entry["params"].begin(); it != entry["params"].end(); ++it)
            {
                std::vector<float> v;
                readFloats(it.value(), v);
                if (!v.empty()) params[it.key()] = v;
            }

        std::unordered_map<std::string, AutoConstantType> autos;
        if (entry.contains("auto_params") && entry["auto_params"].is_object())
            for (auto it = entry["auto_params"].begin(); it != entry["auto_params"].end(); ++it)
                if (it.value().is_string())
                    autos[it.key()] = autoConstantFromString(it.value().get<std::string>());

        MaterialManager::getSingleton().registerProgram(name, vert, frag, params, autos);
        ++count;
    }

    Log::info("MaterialSerializer: program catalog '%s' - %d program(s)", path.c_str(), count);
    return count > 0;
}

bool MaterialSerializer::loadSimpleLibrary(const std::string& path)
{
    // The materials register themselves in MaterialManager by name; the map
    // is only of interest to callers doing slot matching.
    std::map<std::string, Material*> ignored;
    return loadSimpleLibrary(path, ignored);
}

namespace
{
    // The catalog is loaded once, lazily, so nothing has to be configured for
    // a scene to draw. A project that wants a different or extra catalog calls
    // loadProgramCatalog() itself before loading any material.
    void ensureDefaultProgramCatalog()
    {
        static bool tried = false;
        if (tried) return;
        tried = true;
        if (!MaterialManager::getSingleton().hasProgram(MaterialManager::defaultProgramName()))
            MaterialSerializer::loadProgramCatalog("shaders/programs.default.json");
    }
}

bool MaterialSerializer::loadSimpleLibrary(const std::string& path, std::map<std::string, Material*>& outMaterials)
{
    const std::string text = FileSystem::getSingleton().readText(path);
    if (text.empty()) return false;
    // Materials reference programs by name, so the catalog has to exist
    // before the first one is parsed.
    ensureDefaultProgramCatalog();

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
        // A NAME from the program catalog, never a file path, and optional -
        // omitted means the default surface program. The catalog owns the
        // name -> shaders mapping and the uniform defaults, so a material
        // still never sees a shader file or a uniform name.
        const std::string program = entry.value("program",
                                                std::string(MaterialManager::defaultProgramName()));
        Material* material = MaterialManager::getSingleton().createFromProgram(name, program);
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
        if (entry.contains("alpha_test")) pass->setAlphaTest(entry["alpha_test"].get<float>());
        // Folhas e correntes sao planos vistos dos dois lados.
        if (entry.contains("cull"))
            pass->setCullingMode(cullModeFromString(entry["cull"].get<std::string>()));

        if (entry.contains("texture_units") && entry["texture_units"].is_array())
        {
            unsigned short unit = 0;
            for (const auto& tuj : entry["texture_units"])
            {
                // Frame-sequence animated unit (Ogre's "anim_texture"): the
                // pattern carries a %d for the frame index. Loading the frames
                // and driving them belongs here, not in whatever program
                // happens to use the material.
                if (tuj.contains("anim_texture"))
                {
                    const std::string pattern = tuj.value("anim_texture", std::string());
                    const int frameCount = tuj.value("frames", 0);
                    const float fps = tuj.value("fps", 0.0f);
                    if (pattern.empty() || frameCount <= 0 || fps <= 0.0f)
                    {
                        Log::error("MaterialSerializer: anim_texture in '%s' needs 'anim_texture', "
                                   "'frames' and 'fps'", name.c_str());
                        continue;
                    }

                    std::vector<Texture*> frames;
                    frames.reserve(static_cast<size_t>(frameCount));
                    for (int f = 0; f < frameCount; ++f)
                    {
                        char framePath[256];
                        std::snprintf(framePath, sizeof(framePath), pattern.c_str(), f);
                        Texture* frameTex = TextureManager::getSingleton().getByName(framePath);
                        if (!frameTex)
                        {
                            frameTex = TextureManager::getSingleton().createManual(framePath);
                            if (!frameTex->loadFromFile(framePath))
                            {
                                Log::error("MaterialSerializer: failed to load anim frame '%s' (material '%s')",
                                           framePath, name.c_str());
                                continue;
                            }
                        }
                        frames.push_back(frameTex);
                    }

                    if (!frames.empty())
                    {
                        const std::string sampler = tuj.value("sampler", std::string("uCausticTex"));
                        pass->addTextureUnit(unit, frames.front(), sampler);
                        pass->setTextureUnitAnimated(unit, frames, fps);
                    }
                    ++unit;
                    continue;
                }

                const std::string file = tuj.value("texture", std::string());
                if (file.empty())
                {
                    Log::error("MaterialSerializer: texture_unit in material '%s' has no 'texture'", name.c_str());
                    continue;
                }
                const int coordSetEarly = tuj.value("tex_coord_set", 0);
                std::string roleEarly = tuj.value("role", std::string());
                if (roleEarly.empty())
                {
                    // Bibliotecas gravadas pelo motor (o .materials.json que
                    // acompanha um .mcf) guardam o sampler ja resolvido e nao o
                    // role. Sem isto um normal map reentrava como "albedo" e
                    // era descodificado de sRGB, partindo a iluminacao no
                    // caminho da cache mas nao no do .obj.
                    const std::string samplerEarly = tuj.value("sampler", std::string());
                    if (!samplerEarly.empty())
                        roleEarly = roleForSampler(samplerEarly);
                }
                if (roleEarly.empty()) roleEarly = (coordSetEarly == 1) ? "lightmap" : "albedo";
                // Cor autorada converte-se para linear na amostragem; mapas
                // de dados (normais, metallic/roughness, AO) ficam como estao,
                // senao os valores saem errados.
                const bool isColour = (roleEarly == "albedo" || roleEarly == "diffuse" ||
                                       roleEarly == "emissive" || roleEarly == "lightmap" ||
                                       roleEarly == "detail");
                Texture* tex = TextureManager::getSingleton().getByName(file);
                if (!tex)
                {
                    tex = TextureManager::getSingleton().createManual(file);
                    if (!tex->loadFromFile(file, isColour))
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
                // What the texture IS ("role"), which is a separate question
                // from which UVs it samples with ("tex_coord_set"). Those two
                // used to be one field - the role was inferred from the UV set,
                // so a lightmap was "the one on UV1" - which made it impossible
                // to have a normal map, an AO map or anything else.
                //
                // The role maps to the fixed sampler name the shaders declare;
                // a material still never writes a uniform name itself.
                const std::string& role = roleEarly;

                const char* samplerName = nullptr;
                for (const auto& r : kRoles)
                    if (role == r.role) { samplerName = r.sampler; break; }
                if (!samplerName)
                {
                    Log::error("MaterialSerializer: material '%s' has unknown texture role '%s'",
                               name.c_str(), role.c_str());
                    ++unit;
                    continue;
                }
                pass->addTextureUnit(unit, tex, samplerName);
                // Quantas vezes o detail se repete sobre a UV base. So faz
                // sentido para esse papel, por isso nao e um campo geral.
                if (role == "detail")
                {
                    const float detailScale = tuj.value("scale_detail", 8.0f);
                    pass->getFragmentProgramParameters()->setNamedConstant("uDetailScale", detailScale);
                }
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
