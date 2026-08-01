#ifndef __Aurora_Scene_MeshRenderer_H__
#define __Aurora_Scene_MeshRenderer_H__

#include "Aurora/Scene/Component.h"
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

private:
    Mesh* mMesh = nullptr;
    std::vector<Material*> mMaterials;
    std::vector<Material*> mLitMaterials;
};

} // namespace Scene
} // namespace Aurora

#endif
