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

} // namespace Aurora

#endif
