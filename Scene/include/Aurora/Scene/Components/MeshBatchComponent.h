#ifndef __Aurora_Scene_MeshBatchComponent_H__
#define __Aurora_Scene_MeshBatchComponent_H__

#include "Aurora/Scene/Component.h"
#include "Aurora/Math.h"
#include <vector>

namespace Aurora
{

class Mesh;
class Material;
class HardwareVertexBuffer;

namespace Scene
{

// Opt-in GPU-instanced draw of many copies of the same SubMesh+Material as
// ONE draw call, instead of one GameObject+MeshRenderer per copy. Explicit
// and separate from MeshRenderer on purpose: instancing needs the Pass's
// shader to read its model matrix from a per-instance attribute stream
// (see Pass::setSupportsInstancing()) instead of the uModel uniform, which
// per-object systems like stencil shadow volumes (their own extruded
// geometry per caster) aren't built to cooperate with - so this only ever
// affects a GameObject that's explicitly given a MeshBatchComponent, never
// the normal MeshRenderer path.
//
// Static: build() uploads whatever's in the instance list right now, once.
// Add/remove/change instances then call build() again - there's no live
// per-frame re-upload.
class MeshBatchComponent : public ComponentBase<MeshBatchComponent>
{
public:
    static const char* TypeName() { return "MeshBatchComponent"; }

    ~MeshBatchComponent();

    void setMesh(Mesh* mesh) { mMesh = mesh; }
    Mesh* getMesh() const { return mMesh; }

    void setMaterial(Material* mat) { mMaterial = mat; }
    Material* getMaterial() const { return mMaterial; }

    void addInstance(const Mat4& worldTransform) { mInstances.push_back(worldTransform); }
    void clearInstances() { mInstances.clear(); }
    size_t getInstanceCount() const { return mInstances.size(); }

    // Uploads mInstances into a GPU instance buffer, and sets the owner
    // GameObject's local bounds to the union of every instance's mesh
    // bounds (for frustum culling the batch as a whole - see Scene::render()).
    void build();

    HardwareVertexBuffer* getInstanceBuffer() const { return mInstanceBuffer; }

private:
    Mesh* mMesh = nullptr;
    Material* mMaterial = nullptr;
    std::vector<Mat4> mInstances;
    HardwareVertexBuffer* mInstanceBuffer = nullptr;
};

} // namespace Scene
} // namespace Aurora

#endif
