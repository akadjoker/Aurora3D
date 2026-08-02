#ifndef __Aurora_Scene_SkeletalMesh_H__
#define __Aurora_Scene_SkeletalMesh_H__

#include "Aurora/Scene/Animation/Skeleton.h"
#include "Aurora/Scene/Animation/AnimationClip.h"
#include <string>
#include <vector>

namespace Aurora
{

class Mesh;

namespace Scene
{

struct MCFMaterialInfo;

 
class SkeletalMesh
{
public:
    ~SkeletalMesh();

    // Registered name (MeshManager::loadSkeletal's `name` argument) - lets
    // SceneSerializer round-trip a SkeletalAnimatorComponent by name, same
    // convention MeshRenderer's mesh reference already uses (see
    // SceneSerializer.cpp's writeMeshRenderer/readMeshRenderer).
    const std::string& getName() const { return mName; }

    Mesh* getMesh() const { return mMesh; }
    Skeleton& getSkeleton() { return mSkeleton; }
    const Skeleton& getSkeleton() const { return mSkeleton; }
    const std::vector<MCFMaterialInfo>& getMaterials() const { return mMaterials; }

    AnimationClip* findClip(const std::string& name);
    const std::vector<AnimationClip*>& getClips() const { return mClips; }

private:
    friend class MeshManager;

    std::string mName;
    Mesh* mMesh = nullptr;
    Skeleton mSkeleton;
    std::vector<AnimationClip*> mClips; // owned - each heap-allocated individually
                                         // so AnimationPlayer's clip-list pointers
                                         // stay valid as more clips are loaded
    std::vector<MCFMaterialInfo> mMaterials;
};

} // namespace Scene
} // namespace Aurora

#endif
