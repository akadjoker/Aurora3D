#ifndef __Aurora_Scene_BoneAttachment_H__
#define __Aurora_Scene_BoneAttachment_H__

#include "Aurora/Scene/Component.h"
#include <string>

namespace Aurora
{
namespace Scene
{

class SkeletalAnimatorComponent;

// Follows one bone of another GameObject's skeleton every frame - the
// generalized version of the axis-marker proof of concept CSShadowsDemo used
// before this existed (see its kAttachBoneIndex comment). Attach this
// component's own GameObject as a CHILD of the source character
// (sourceGo->addChild(weaponGo)) so the character's own world transform
// (position/scale of the whole rig) is handled by the normal parent-child
// hierarchy - onUpdate() only needs to set this GameObject's LOCAL transform
// to the bone's local (object-space) pose each frame.
class BoneAttachment : public ComponentBase<BoneAttachment>
{
public:
    static const char* TypeName() { return "BoneAttachment"; }

    // `source` is the character's SkeletalAnimatorComponent (its GameObject
    // must be this component's owner's parent, or an ancestor, for the
    // world transform to compose correctly). Resolves boneName once here
    // (not every frame) via source's SkeletalMesh.
    void bind(SkeletalAnimatorComponent* source, const std::string& boneName);
    void bind(SkeletalAnimatorComponent* source, int boneIndex);

    int getBoneIndex() const { return mBoneIndex; }

    void onUpdate(float dt) override;

private:
    SkeletalAnimatorComponent* mSource = nullptr;
    int mBoneIndex = -1;
};

} // namespace Scene
} // namespace Aurora

#endif
