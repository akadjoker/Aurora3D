#include "Aurora/Scene/Components/MeshBatchComponent.h"
#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/ComponentRegistration.h"
#include "Aurora/Mesh.h"
#include "Aurora/HardwareBuffer.h"
#include <cstring>

namespace Aurora
{
namespace Scene
{

MeshBatchComponent::~MeshBatchComponent()
{
    delete mInstanceBuffer;
}

void MeshBatchComponent::build()
{
    delete mInstanceBuffer;
    mInstanceBuffer = nullptr;
    if (mInstances.empty() || !mMesh) return;

    mInstanceBuffer = new HardwareVertexBuffer(sizeof(Mat4), mInstances.size(), HBU_STATIC);
    mInstanceBuffer->lock();
    std::memcpy(mInstanceBuffer->getDataPtr(), mInstances.data(), mInstances.size() * sizeof(Mat4));
    mInstanceBuffer->unlock();

    GameObject* owner = getOwner();
    if (!owner) return;

    BoundingBox meshBounds = mMesh->getBoundingBox();
    BoundingBox merged;
    bool first = true;
    for (const Mat4& m : mInstances)
    {
        BoundingBox b = BoundingBox::TransformBoundingBox(meshBounds, m);
        if (first) { merged = b; first = false; }
        else merged.Merge(b);
    }
    owner->setLocalBounds(merged);
}

AURORA_REGISTER_COMPONENT(MeshBatchComponent)

} // namespace Scene
} // namespace Aurora
