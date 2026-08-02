#include "Aurora/Scene/SkeletalMesh.h"
#include "Loaders/MCFReader.h" // MCFMaterialInfo's full definition (mMaterials is a vector<MCFMaterialInfo>)

namespace Aurora
{
namespace Scene
{

SkeletalMesh::~SkeletalMesh()
{
    for (AnimationClip* c : mClips) delete c;
}

AnimationClip* SkeletalMesh::findClip(const std::string& name)
{
    for (AnimationClip* c : mClips)
        if (c && c->name() == name) return c;
    return nullptr;
}

} // namespace Scene
} // namespace Aurora
