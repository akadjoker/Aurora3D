#ifndef __Aurora_Scene_Loaders_MCFReader_H__
#define __Aurora_Scene_Loaders_MCFReader_H__

#include "Aurora/ByteArray.h"
#include "Aurora/Math.h"
#include <string>
#include <vector>

namespace Aurora
{

class Mesh;

namespace Scene
{

class Skeleton;
class AnimationClip;


// CHUNK_MATS is a name-only slot table now (v2.00) - real material data
// (color, textures, techniques/passes) lives entirely in the sibling
// "<mesh>.materials.json" (see Aurora::Scene::MaterialSerializer and
// MeshManager::materialLibraryOf), not in the mesh file itself.
struct MCFMaterialInfo
{
    std::string name;
};

 
bool ReadMCFSkeleton(const std::string& filename, ByteArray& data, Skeleton* outSkeleton);

 
bool ReadMCFAnimation(const std::string& filename, ByteArray& data, AnimationClip* outClip,
                      const Skeleton& skeleton);

 
bool ReadMCFMesh(const std::string& filename, ByteArray& data, Mesh* outMesh,
                 std::vector<MCFMaterialInfo>* outMaterials, std::string* outSkeletonLink);

} // namespace Scene
} // namespace Aurora

#endif
