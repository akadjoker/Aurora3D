#include "Aurora/Scene/Components/SkeletalAnimatorComponent.h"
#include "Aurora/Scene/SkeletalMesh.h"
#include "Aurora/Scene/Components/MeshRenderer.h"
#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/ComponentRegistration.h"

namespace Aurora
{
namespace Scene
{

void SkeletalAnimatorComponent::bind(SkeletalMesh* skel)
{
    mSkeletalMesh = skel;
    mMeshRenderer = getOwner() ? getOwner()->getComponent<MeshRenderer>() : nullptr;
    if (!skel) return;

    Skeleton& skeleton = skel->getSkeleton();
    mLocals.assign((size_t)skeleton.bone_count(), LocalPose());
    mGlobals.assign((size_t)skeleton.bone_count(), Mat4());
    mPalette.assign((size_t)skeleton.bone_count(), Mat4());
    mPlayer.bind(&skeleton, &skel->getClips());
}

void SkeletalAnimatorComponent::play(const std::string& clip, PlayMode mode, float blendTime)
{
    mPlayer.play(clip, mode, blendTime);
}

void SkeletalAnimatorComponent::onUpdate(float dt)
{
    if (!mSkeletalMesh || mLocals.empty()) return;

    mPlayer.update(dt, mLocals.data());
    mSkeletalMesh->getSkeleton().evaluate(mLocals.data(), mGlobals.data(), mPalette.data());

    if (mMeshRenderer)
        mMeshRenderer->setBonePalette(mPalette.data(), (int)mPalette.size());
}

AURORA_REGISTER_COMPONENT(SkeletalAnimatorComponent)

} // namespace Scene
} // namespace Aurora
