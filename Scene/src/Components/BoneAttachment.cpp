#include "Aurora/Scene/Components/BoneAttachment.h"
#include "Aurora/Scene/Components/SkeletalAnimatorComponent.h"
#include "Aurora/Scene/SkeletalMesh.h"
#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/ComponentRegistration.h"
#include "Aurora/Log.h"
#include <cmath>

namespace Aurora
{
namespace Scene
{

void BoneAttachment::bind(SkeletalAnimatorComponent* source, const std::string& boneName)
{
    int idx = (source && source->getSkeletalMesh())
        ? source->getSkeletalMesh()->getSkeleton().find_bone(boneName.c_str())
        : -1;
    if (idx < 0)
        Log::error("BoneAttachment: bone '%s' not found on source skeleton", boneName.c_str());
    bind(source, idx);
}

void BoneAttachment::bind(SkeletalAnimatorComponent* source, int boneIndex)
{
    mSource = source;
    mBoneIndex = boneIndex;
}

void BoneAttachment::onUpdate(float /*dt*/)
{
    if (!mSource || mBoneIndex < 0) return;
    const std::vector<Mat4>& globals = mSource->getGlobals();
    if (mBoneIndex >= (int)globals.size()) return;
    GameObject* owner = getOwner();
    if (!owner) return;

    // Decompose the bone's global (object-space) matrix into local TRS -
    // same Shepperd's-method approach Skeleton::bind_pose already uses to
    // go the other way (TRS -> matrix). owner is expected to be a CHILD of
    // the source character's GameObject (see this class's own header
    // comment), so setting a LOCAL transform here is enough - the parent
    // hierarchy applies the character's own world position/scale on top.
    const Mat4& m = globals[(size_t)mBoneIndex];
    Vec3 position(m.c[3][0], m.c[3][1], m.c[3][2]);
    Vec3 scale(
        sqrtf(m.c[0][0] * m.c[0][0] + m.c[0][1] * m.c[0][1] + m.c[0][2] * m.c[0][2]),
        sqrtf(m.c[1][0] * m.c[1][0] + m.c[1][1] * m.c[1][1] + m.c[1][2] * m.c[1][2]),
        sqrtf(m.c[2][0] * m.c[2][0] + m.c[2][1] * m.c[2][1] + m.c[2][2] * m.c[2][2]));
    const float sx = scale.x > 1e-8f ? 1.f / scale.x : 0.f;
    const float sy = scale.y > 1e-8f ? 1.f / scale.y : 0.f;
    const float sz = scale.z > 1e-8f ? 1.f / scale.z : 0.f;
    const float r[3][3] = {
        {m.c[0][0] * sx, m.c[1][0] * sy, m.c[2][0] * sz},
        {m.c[0][1] * sx, m.c[1][1] * sy, m.c[2][1] * sz},
        {m.c[0][2] * sx, m.c[1][2] * sy, m.c[2][2] * sz},
    };
    Quaternion rotation = Quaternion::FromRotation(r);

    owner->setPosition(position);
    owner->setRotation(rotation);
    owner->setScale(scale);
}

AURORA_REGISTER_COMPONENT(BoneAttachment)

} // namespace Scene
} // namespace Aurora
