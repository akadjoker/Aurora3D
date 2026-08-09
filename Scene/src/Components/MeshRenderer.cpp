#include "Aurora/Scene/Components/MeshRenderer.h"
#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/ComponentRegistration.h"
#include "Aurora/Mesh.h"
#include <algorithm>

namespace Aurora
{
namespace Scene
{

void MeshRenderer::setMesh(Mesh* mesh)
{
    mMesh = mesh;
    size_t count = mesh ? mesh->getSubMeshes().size() : 0;
    mMaterials.assign(count, nullptr);
    mLitMaterials.assign(count, nullptr);
    mShadowCasterMaterials.assign(count, nullptr);
    if (mMesh)
    {
        // Auto-bind each submesh's material from Mesh::getMaterial(slot) -
        // the same table MeshManager fills from a mesh's companion
        // "<file>.materials.json" (or whatever the caller bound by hand via
        // Mesh::setMaterial()) - so a mesh with real slot bindings just
        // works without the caller re-deriving submesh->material by hand.
        // setMaterial(i, ...)/setMaterial(mat) below can still override.
        const std::vector<SubMesh*>& subMeshes = mMesh->getSubMeshes();
        for (size_t i = 0; i < subMeshes.size(); ++i)
        {
            if (Material* bound = mMesh->getMaterial(subMeshes[i]->materialName))
                mMaterials[i] = bound;
        }
        if (getOwner())
            getOwner()->setLocalBounds(mMesh->getBoundingBox());
    }
}

void MeshRenderer::setMaterial(size_t subMeshIndex, Material* mat)
{
    if (subMeshIndex < mMaterials.size())
        mMaterials[subMeshIndex] = mat;
}

Material* MeshRenderer::getMaterial(size_t subMeshIndex) const
{
    return subMeshIndex < mMaterials.size() ? mMaterials[subMeshIndex] : nullptr;
}

void MeshRenderer::setMaterial(Material* mat)
{
    std::fill(mMaterials.begin(), mMaterials.end(), mat);
}

void MeshRenderer::setLitMaterial(size_t subMeshIndex, Material* mat)
{
    if (subMeshIndex < mLitMaterials.size())
        mLitMaterials[subMeshIndex] = mat;
}

Material* MeshRenderer::getLitMaterial(size_t subMeshIndex) const
{
    return subMeshIndex < mLitMaterials.size() ? mLitMaterials[subMeshIndex] : nullptr;
}

void MeshRenderer::setLitMaterial(Material* mat)
{
    std::fill(mLitMaterials.begin(), mLitMaterials.end(), mat);
}

void MeshRenderer::setShadowCasterMaterial(size_t subMeshIndex, Material* mat)
{
    if (subMeshIndex < mShadowCasterMaterials.size())
        mShadowCasterMaterials[subMeshIndex] = mat;
}

Material* MeshRenderer::getShadowCasterMaterial(size_t subMeshIndex) const
{
    return subMeshIndex < mShadowCasterMaterials.size() ? mShadowCasterMaterials[subMeshIndex] : nullptr;
}

void MeshRenderer::setShadowCasterMaterial(Material* mat)
{
    std::fill(mShadowCasterMaterials.begin(), mShadowCasterMaterials.end(), mat);
}

AURORA_REGISTER_COMPONENT(MeshRenderer)

} // namespace Scene
} // namespace Aurora
