/** ****************************************************************************
  Aurora-style Mesh/SubMesh containers.
**************************************************************************** */
#ifndef __Mesh_H__
#define __Mesh_H__

#include "VertexData.h"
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

private:
    MeshManager() {}
    std::map<std::string, Mesh*> mMeshes;
};

} // namespace Aurora

#endif
