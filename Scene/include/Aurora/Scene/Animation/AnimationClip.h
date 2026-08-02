#ifndef __Aurora_Scene_Animation_AnimationClip_H__
#define __Aurora_Scene_Animation_AnimationClip_H__

#include "Aurora/Scene/Animation/Skeleton.h"
#include <string>
#include <vector>

namespace Aurora
{
namespace Scene
{

// Ported from razor3d/scene/{include/scene,src}/AnimationClip.{hpp,cpp}.
// One bone's keyframe track. Keyframes are sorted by time; sampling uses
// Ogre's scheme (AnimationTrack::getInterpolatedKeyFrame): find the pair
// around t, lerp position/scale, nlerp rotation (Ogre's default IM_LINEAR).
struct BoneTrack
{
    int bone = -1; // index into the skeleton (bound by name at load)
    std::vector<float> times;
    std::vector<Vec3> positions;      // one per key
    std::vector<Quaternion> rotations;
    std::vector<Vec3> scales;
};

// A shareable animation clip ("Run", "Wave"): tracks for the bones it
// animates. Bones without a track keep whatever pose the caller left in the
// buffer (the bind pose, or a lower layer's result) - that's what makes
// per-body-part layering work without any explicit bone mask (see
// AnimationPlayer.h's AnimationLayer for the mask machinery too - MCF
// clips built by authoring separate per-body-part clips can skip masks
// entirely, same as razor3d's own demos do).
class AnimationClip
{
public:
    const std::string& name() const { return m_name; }
    float duration() const { return m_duration; }

    // samples every track at time t (seconds, caller wraps/clamps) into
    // `out` (skeleton bone_count() long)
    void sample(float t, LocalPose* out) const;

    // building (the MCF loader fills these from CHUNK_CHAN/CHUNK_KEYS)
    void set_name(const std::string& n) { m_name = n; }
    void set_duration(float d) { m_duration = d; }
    std::vector<BoneTrack>& tracks() { return m_tracks; }
    const std::vector<BoneTrack>& tracks() const { return m_tracks; }

private:
    std::string m_name;
    float m_duration = 0.f;
    std::vector<BoneTrack> m_tracks;
};

} // namespace Scene
} // namespace Aurora

#endif
