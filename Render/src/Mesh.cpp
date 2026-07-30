/** ****************************************************************************
  Mesh implementation.
**************************************************************************** */
#include "Aurora/Mesh.h"

namespace Aurora
{

SubMesh* Mesh::createSubMesh()
{
    SubMesh* sm = new SubMesh();
    sm->vertexData = new VertexData();
    sm->indexData = new IndexData();
    mSubMeshes.push_back(sm);
    return sm;
}

Mesh* MeshManager::createManual(const std::string& name)
{
    Mesh* m = new Mesh(name);
    mMeshes[name] = m;
    return m;
}

Mesh* MeshManager::getByName(const std::string& name) const
{
    auto it = mMeshes.find(name);
    return (it != mMeshes.end()) ? it->second : nullptr;
}

void MeshManager::remove(const std::string& name)
{
    auto it = mMeshes.find(name);
    if (it != mMeshes.end())
    {
        it->second->release();
        delete it->second;
        mMeshes.erase(it);
    }
}

void MeshManager::removeAll()
{
    for (auto& kv : mMeshes)
    {
        kv.second->release();
        delete kv.second;
    }
    mMeshes.clear();
}

MeshManager::~MeshManager()
{
    removeAll();
}

} // namespace Aurora
