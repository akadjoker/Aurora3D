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

 
// One texture slot on a material - CHUNK_MATS only stores the textures that
// actually exist (see Scene/src/Loaders/MCFMeshFormat.hpp's "u8 textureCount
// - only EXISTING textures are stored, no empty"), so this is a sparse list
// rather than fixed named fields.
struct MCFMaterialTexture
{
    u8 type = 0;   // MCFTextureType: 0 albedo, 1 normal, 2 detail, 3 lightmap, 4 emissive
    u8 uvSet = 0;  // which UV set (index into VES_TEXTURE_COORDINATES, locations 3..7)
    float scale = 1.f;
    std::string path;
};

struct MCFMaterialInfo
{
    std::string name;
    u8 kind = 0; // MCFMaterialKind: 0 basic, 1 reflective, 2 pbr
    Vec3 baseColor;
    float metallic = 0.f, roughness = 0.f, specular = 0.f, shininess = 0.f;
    std::vector<MCFMaterialTexture> textures;
};

 
bool ReadMCFSkeleton(const std::string& filename, ByteArray& data, Skeleton* outSkeleton);

 
bool ReadMCFAnimation(const std::string& filename, ByteArray& data, AnimationClip* outClip,
                      const Skeleton& skeleton);

 
bool ReadMCFMesh(const std::string& filename, ByteArray& data, Mesh* outMesh,
                 std::vector<MCFMaterialInfo>* outMaterials, std::string* outSkeletonLink);

} // namespace Scene
} // namespace Aurora

#endif
