#include "Aurora/Scene/Components/ShadowVolumeComponent.h"
#include "Aurora/Scene/Components/MeshRenderer.h"
#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/ComponentRegistration.h"
#include "Aurora/Mesh.h"
#include "Aurora/Log.h"

namespace Aurora
{
namespace Scene
{

void ShadowVolumeComponent::build()
{
    MeshRenderer* mr = getOwner() ? getOwner()->getComponent<MeshRenderer>() : nullptr;
    if (!mr || !mr->getMesh())
    {
        Log::error("ShadowVolumeComponent::build(): owner needs a MeshRenderer with a mesh already set");
        return;
    }

    const std::vector<SubMesh*>& subMeshes = mr->getMesh()->getSubMeshes();
    mEdgeLists.clear();
    mEdgeLists.resize(subMeshes.size());
    for (size_t i = 0; i < subMeshes.size(); ++i)
        mEdgeLists[i].build(subMeshes[i]);
}

AURORA_REGISTER_COMPONENT(ShadowVolumeComponent)

} // namespace Scene
} // namespace Aurora
