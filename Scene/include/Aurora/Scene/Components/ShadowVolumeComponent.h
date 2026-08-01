#ifndef __Aurora_Scene_ShadowVolumeComponent_H__
#define __Aurora_Scene_ShadowVolumeComponent_H__

#include "Aurora/Scene/Component.h"
#include "Aurora/ShadowVolume.h"
#include <vector>

namespace Aurora
{
namespace Scene
{

// Marks a GameObject (which must also carry a MeshRenderer) as a stencil
// shadow caster. Owns one ShadowEdgeList per submesh - pure silhouette
// topology, built once from the owner's mesh - and nothing else: no
// drawing of its own, same "opt-in, explicit" convention as
// MeshBatchComponent.
//
// Scene::renderShadowVolumes() walks every GameObject carrying one of
// these, extrudes each submesh's volume toward/away from a given light and
// draws it. It does NOT set up stencil state, pick ambient/lit materials,
// or decide how many passes to run - that 3-pass (ambient / stencil /
// lit-masked) orchestration is a rendering-technique choice and stays in
// the demo, the same reasoning that keeps forward-vs-deferred pipeline
// choice out of Scene (see RenderSystem::setRenderPipeline()).
class ShadowVolumeComponent : public ComponentBase<ShadowVolumeComponent>
{
public:
    static const char* TypeName() { return "ShadowVolumeComponent"; }

    // Rebuilds every submesh's edge list from the owner's MeshRenderer.
    // Call once after the mesh is set (edge topology doesn't depend on the
    // owner's transform, so this never needs to run again unless the mesh
    // itself changes).
    void build();

    size_t getSubMeshCount() const { return mEdgeLists.size(); }
    ShadowEdgeList& getEdgeList(size_t subMeshIndex) { return mEdgeLists[subMeshIndex]; }

private:
    std::vector<ShadowEdgeList> mEdgeLists;
};

} // namespace Scene
} // namespace Aurora

#endif
