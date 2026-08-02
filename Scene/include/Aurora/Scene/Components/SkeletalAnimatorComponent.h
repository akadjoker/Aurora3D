#ifndef __Aurora_Scene_SkeletalAnimatorComponent_H__
#define __Aurora_Scene_SkeletalAnimatorComponent_H__

#include "Aurora/Scene/Component.h"
#include "Aurora/Scene/Animation/AnimationPlayer.h"
#include <vector>

namespace Aurora
{
namespace Scene
{

class SkeletalMesh;
class MeshRenderer;

// Per-instance playback for a shared SkeletalMesh (see SkeletalMesh.h /
// MeshManager::loadSkeletal) - owns the AnimationPlayer state machine plus
// this instance's own pose/global/palette buffers, and every onUpdate()
// advances the player, evaluates the skeleton into a fresh bone palette, and
// pushes it onto the sibling MeshRenderer (MeshRenderer::setBonePalette) so
// RenderPipeline uploads it for the next draw. Several GameObjects can bind
// the same SkeletalMesh and each animate independently - only the shared
// Skeleton/clip data is read-only/shared, everything here is per-instance.
class SkeletalAnimatorComponent : public ComponentBase<SkeletalAnimatorComponent>
{
public:
    static const char* TypeName() { return "SkeletalAnimatorComponent"; }

    // Binds this instance to `skel`'s skeleton + clip list and (re)sizes the
    // pose/global/palette buffers. Call once after adding this component and
    // its sibling MeshRenderer (setMesh(skel->getMesh())).
    void bind(SkeletalMesh* skel);

    // Convenience -> layer(0).play(...), see AnimationPlayer::play().
    void play(const std::string& clip, PlayMode mode = PlayMode::Loop, float blendTime = 0.2f);

    AnimationPlayer& getPlayer() { return mPlayer; }
    const AnimationPlayer& getPlayer() const { return mPlayer; }

    // Global bone matrices from the last onUpdate() - used by a
    // BoneAttachment-style component to read a specific bone's world
    // transform (see CSShadowsDemo's kAttachBoneIndex debug draw for the
    // proof-of-concept this generalizes).
    const std::vector<Mat4>& getGlobals() const { return mGlobals; }
    SkeletalMesh* getSkeletalMesh() const { return mSkeletalMesh; }

    void onUpdate(float dt) override;

private:
    SkeletalMesh* mSkeletalMesh = nullptr;
    MeshRenderer* mMeshRenderer = nullptr; // sibling, found via getOwner() on bind()
    AnimationPlayer mPlayer;
    std::vector<LocalPose> mLocals;
    std::vector<Mat4> mGlobals;
    std::vector<Mat4> mPalette;
};

} // namespace Scene
} // namespace Aurora

#endif
