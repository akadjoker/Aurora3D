#ifndef __Aurora_Scene_MeshRenderer_H__
#define __Aurora_Scene_MeshRenderer_H__

#include "Aurora/Scene/Component.h"
#include "Aurora/Math.h"
#include <vector>

namespace Aurora
{

class Mesh;
class Material;

namespace Scene
{

 
class MeshRenderer : public ComponentBase<MeshRenderer>
{
public:
    static const char* TypeName() { return "MeshRenderer"; }

    // Sets the mesh and, if already attached to a GameObject (always true -
    // addComponent<MeshRenderer>() attaches before returning the pointer
    // this is called on), pushes Mesh::getBoundingBox() onto the owner via
    // setLocalBounds() - that's what frustum culling in Scene::render()
    // tests against.
    void setMesh(Mesh* mesh);
    Mesh* getMesh() const { return mMesh; }

    void setMaterial(size_t subMeshIndex, Material* mat);
    Material* getMaterial(size_t subMeshIndex) const;

    // Convenience: assigns the same material to every submesh.
    void setMaterial(Material* mat);

    // Second, optional material per submesh - only used by
    // Scene::renderShadowed()'s per-light additive pass (see that method).
    // Null (the default) means "this submesh gets no per-light lit
    // contribution", e.g. an unlit/emissive object. A normal lit+shadowed
    // object sets both: setMaterial() for the once-per-frame ambient pass,
    // setLitMaterial() for the once-per-light pass.
    void setLitMaterial(size_t subMeshIndex, Material* mat);
    Material* getLitMaterial(size_t subMeshIndex) const;
    void setLitMaterial(Material* mat);

    // Third, optional material per submesh - the depth-only shader used
    // when this submesh is drawn into a CascadedShadowMap cascade (see
    // Scene::updateShadowMaps()). Null (the default) means "use whichever
    // generic caster material the Scene was configured with" - only set
    // this explicitly for submeshes that need something non-generic in the
    // caster pass too, e.g. alpha-tested foliage sampling its colour
    // texture and discarding instead of writing a solid depth quad.
    // Submeshes whose getMaterial()'s Material::getCastShadows() is false
    // never get walked into the caster pass regardless of this.
    void setShadowCasterMaterial(size_t subMeshIndex, Material* mat);
    Material* getShadowCasterMaterial(size_t subMeshIndex) const;
    void setShadowCasterMaterial(Material* mat);

    // GPU skinning palette (global * inverseBind per bone, see
    // Skeleton::evaluate) - set every frame by this GameObject's
    // SkeletalAnimatorComponent, read by Scene::queueEntry when it queues
    // this renderer's submeshes so RenderPipeline can upload it (uBoneMatrices[])
    // right before the draw call, same per-item-uniform pattern already used
    // for per-object light selection. Not owned here - the palette buffer
    // lives in the SkeletalAnimatorComponent, this is just a view onto it.
    void setBonePalette(const Mat4* palette, int count) { mBonePalette = palette; mBoneCount = count; }
    const Mat4* getBonePalette() const { return mBonePalette; }
    int getBoneCount() const { return mBoneCount; }

private:
    Mesh* mMesh = nullptr;
    std::vector<Material*> mMaterials;
    std::vector<Material*> mLitMaterials;
    std::vector<Material*> mShadowCasterMaterials;
    const Mat4* mBonePalette = nullptr;
    int mBoneCount = 0;
};

} // namespace Scene
} // namespace Aurora

#endif
