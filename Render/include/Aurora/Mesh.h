/** ****************************************************************************
  Aurora-style Mesh/SubMesh containers.
**************************************************************************** */
#ifndef __Mesh_H__
#define __Mesh_H__

#include "VertexData.h"
#include "Aurora/Math.h"
#include <string>
#include <vector>
#include <map>
#include <memory>

namespace Aurora
{

class SubMesh
{
public:
    SubMesh()
        : vertexData(nullptr), indexData(nullptr), useSharedVertices(false) {}

    ~SubMesh()
    {
        delete vertexData;
        delete indexData;
    }

    // Release GL buffers owned by this submesh (memory freed in destructor).
    void release()
    {
        if (vertexData) vertexData->release();
        if (indexData) indexData->release();
    }

    // CPU-side vertex/index access, for picking, physics cook, bounding boxes,
    // etc. Reads straight from HardwareBuffer's shadow copy (no GPU readback).
    // Positions are in object space, indices are 0-based relative to them -
    // i.e. positions[indices[i]] gives you the i-th triangle vertex directly.
    bool getPositions(std::vector<Vec3>& outPositions) const;
    // False if this submesh has no VES_NORMAL element authored (not every
    // mesh has one - safe to fall back to a face normal from getPositions()
    // + getIndices() via cross product when this returns false).
    bool getNormals(std::vector<Vec3>& outNormals) const;
    void getIndices(std::vector<unsigned int>& outIndices) const;
    BoundingBox getBoundingBox() const;

    VertexData* vertexData;
    IndexData* indexData;
    bool useSharedVertices;
    std::string materialName;
};

class Mesh
{
public:
    explicit Mesh(const std::string& name) : mName(name) {}

    ~Mesh()
    {
        for (SubMesh* s : mSubMeshes) delete s;
    }

    // Release GL objects of all submeshes (memory freed in destructor).
    void release()
    {
        for (SubMesh* s : mSubMeshes) s->release();
    }

    SubMesh* createSubMesh();
    const std::string& getName() const { return mName; }
    const std::vector<SubMesh*>& getSubMeshes() const { return mSubMeshes; }

    // Merges all submeshes' bounding boxes (object space).
    BoundingBox getBoundingBox() const;

private:
    std::string mName;
    std::vector<SubMesh*> mSubMeshes;
};

class MeshManager
{
public:
    static MeshManager& getSingleton()
    {
        static MeshManager inst;
        return inst;
    }

    ~MeshManager();

    Mesh* createManual(const std::string& name);
    Mesh* getByName(const std::string& name) const;
    void remove(const std::string& name);
    void removeAll();

    // Mesh authoring utilities - normals/tangents generation and permanent
    // vertex transforms. Kept OUTSIDE SubMesh/Mesh on purpose (mirrors Ogre):
    // Mesh is a dumb data container, these are one-shot operations that
    // read/write straight through HardwareVertexBuffer's CPU shadow copy
    // (see SubMesh::getPositions()). Implementation lives in MeshUtils.cpp.
    //
    // Skeletal animation is a separate, bigger subsystem (Skeleton/Bone/
    // Animation classes + VES_BLEND_INDICES/WEIGHTS + a skinning pass) and is
    // not part of this - in Ogre that's Skeleton/Entity, not MeshManager.

    // Recomputes VES_NORMAL from triangle geometry (area-weighted vertex
    // normal averaging). Requires the submesh to already have a VES_NORMAL
    // element in its VertexDeclaration. Returns false if it doesn't.
    bool generateNormals(SubMesh* subMesh);
    bool generateNormals(Mesh* mesh);

    // Recomputes VES_TANGENT from positions + UV set 0 + normals (Lengyel's
    // method). Requires VES_TANGENT and VES_TEXTURE_COORDINATES(0) elements
    // already present. Returns false if either is missing.
    bool generateTangents(SubMesh* subMesh);
    bool generateTangents(Mesh* mesh);

    // Bakes a transform permanently into vertex data: position by m, normal/
    // tangent by m's inverse-transpose (correct under non-uniform scale). Use
    // to fix importer axis conventions or to merge static geometry into
    // world space before discarding the scene node.
    bool transform(SubMesh* subMesh, const Mat4& m);
    bool transform(Mesh* mesh, const Mat4& m);

private:
    MeshManager() {}
    std::map<std::string, Mesh*> mMeshes;
};

} // namespace Aurora

#endif
