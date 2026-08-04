#ifndef __Aurora_Scene_MaterialSerializer_H__
#define __Aurora_Scene_MaterialSerializer_H__

#include <string>
#include <map>

namespace Aurora
{

class Material;

namespace Scene
{

// Loads/saves a Material (every Technique/Pass: programs, texture units,
// depth/cull/blend state, named + auto constants) to/from a JSON file, so
// materials live as real assets under assets/materials/ instead of being
// built by hand in C++ per demo. Lives in Scene (not Render) for the same
// reason OgreMeshReader does - Render stays pure OpenGL/GPU objects with no
// idea files or asset formats exist; Scene is the layer that knows how to
// turn content on disk into those objects.
//
// This header stays JSON-free on purpose, same convention as
// Scene/SceneSerializer.h - MaterialSerializer.cpp is the only translation
// unit that includes nlohmann/json.hpp for materials, instead of that
// (expensive to compile) include spreading into Material.h/Pass and every
// file that touches a material.
//
// Vertex/fragment/geometry program source is itself a referenced file (see
// GpuProgramManager::createProgramFromFile) - shader GLSL never lives
// inline in the material JSON, and is only actually compiled once per
// distinct program name (GpuProgramManager already dedupes by name).
class MaterialSerializer
{
public:
    // Loads 'path', creates the Material in MaterialManager under the name
    // given in the file, and returns it (or null on failure - malformed
    // JSON, missing shader file, etc).
    static Material *load(const std::string &path);

    // Writes 'material' out as a JSON file at 'path'.
    static bool save(const Material &material, const std::string &path);

    // One editable file for every material slot used by a mesh.
    static bool loadLibrary(const std::string &path,
                            std::map<std::string, Material*> &outMaterials);
    static bool saveLibrary(const std::map<std::string, Material*> &materials,
                            const std::string &path);
};

} // namespace Scene
} // namespace Aurora

#endif
