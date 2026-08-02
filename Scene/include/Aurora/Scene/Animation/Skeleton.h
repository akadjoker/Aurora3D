#ifndef __Aurora_Scene_Animation_Skeleton_H__
#define __Aurora_Scene_Animation_Skeleton_H__

#include "Aurora/Math.h"
#include <string>
#include <vector>

namespace Aurora
{
namespace Scene
{

struct Bone
{
    std::string name;
    int parent = -1;   // index into the bone array, -1 = root
    Mat4 bindLocal;    // local transform at bind time
    Mat4 inverseBind;  // world->bone at bind time
};

// A bone's animated local transform. Clips sample into arrays of these;
// blending mixes them; Skeleton::evaluate turns them into skinning matrices.
struct LocalPose
{
    Vec3 position = Vec3(0.f, 0.f, 0.f);
    Quaternion rotation = Quaternion::Identity();
    Vec3 scale = Vec3(1.f, 1.f, 1.f);
};

// Skeleton definition: the bone hierarchy + bind data. Shared, read-only at
// runtime - per-instance state (poses, palettes) lives with whatever owns
// an AnimationPlayer for this skeleton (see AnimationPlayer.h).
class Skeleton
{
public:
    bool empty() const { return m_bones.empty(); }
    int bone_count() const { return (int)m_bones.size(); }
    const Bone& bone(int i) const { return m_bones[(size_t)i]; }
    int find_bone(const char* name) const; // -1 if missing

    // fills `out` with each bone's bind-time local pose (the rest pose -
    // also the starting point for blending)
    void bind_pose(LocalPose* out) const;

    // locals -> global matrices -> skinning palette (global * inverseBind).
    // `globals` may be null if only the palette is wanted; both arrays are
    // bone_count() long. Single forward pass (m_order guarantees parents
    // precede children).
    void evaluate(const LocalPose* locals, Mat4* globals, Mat4* palette) const;

    // building (the MCF loader uses this while parsing CHUNK_BONE)
    void add_bone(const char* name, int parent, const Mat4& bindLocal,
                  const Mat4& inverseBind);
    // call once after the last add_bone: builds the topological evaluation
    // order (exporters can emit bones out of parent-before-child order -
    // evaluating in file order would read such a parent one frame late)
    void finalize();

private:
    std::vector<Bone> m_bones;
    std::vector<u16> m_order; // parents always before children
};

} // namespace Scene
} // namespace Aurora

#endif
