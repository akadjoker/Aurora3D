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
    if (mMesh && getOwner())
        getOwner()->setLocalBounds(mMesh->getBoundingBox());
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
