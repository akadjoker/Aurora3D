/** ****************************************************************************
  Mesh implementation.
**************************************************************************** */
#include "Aurora/Mesh.h"
#include <cstring>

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

bool SubMesh::getPositions(std::vector<Vec3>& outPositions) const
{
    outPositions.clear();
    if (!vertexData) return false;

    const VertexElement* posElement = nullptr;
    for (const auto& e : vertexData->vertexDeclaration->getElements())
    {
        if (e.semantic == VES_POSITION) { posElement = &e; break; }
    }
    if (!posElement) return false;

    HardwareVertexBuffer* vb = vertexData->vertexBufferBinding->getBuffer(posElement->source);
    if (!vb) return false;

    const unsigned char* base = static_cast<const unsigned char*>(vb->getShadowData());
    size_t vertexSize = vb->getVertexSize();

    outPositions.reserve(vertexData->vertexCount);
    for (size_t i = 0; i < vertexData->vertexCount; ++i)
    {
        const unsigned char* v = base + (vertexData->vertexStart + i) * vertexSize + posElement->offset;
        float x, y, z;
        std::memcpy(&x, v, sizeof(float));
        std::memcpy(&y, v + sizeof(float), sizeof(float));
        std::memcpy(&z, v + 2 * sizeof(float), sizeof(float));
        outPositions.emplace_back(x, y, z);
    }
    return true;
}

bool SubMesh::getNormals(std::vector<Vec3>& outNormals) const
{
    outNormals.clear();
    if (!vertexData) return false;

    const VertexElement* normElement = nullptr;
    for (const auto& e : vertexData->vertexDeclaration->getElements())
    {
        if (e.semantic == VES_NORMAL) { normElement = &e; break; }
    }
    if (!normElement) return false;

    HardwareVertexBuffer* vb = vertexData->vertexBufferBinding->getBuffer(normElement->source);
    if (!vb) return false;

    const unsigned char* base = static_cast<const unsigned char*>(vb->getShadowData());
    size_t vertexSize = vb->getVertexSize();

    outNormals.reserve(vertexData->vertexCount);
    for (size_t i = 0; i < vertexData->vertexCount; ++i)
    {
        const unsigned char* v = base + (vertexData->vertexStart + i) * vertexSize + normElement->offset;
        float x, y, z;
        std::memcpy(&x, v, sizeof(float));
        std::memcpy(&y, v + sizeof(float), sizeof(float));
        std::memcpy(&z, v + 2 * sizeof(float), sizeof(float));
        outNormals.emplace_back(x, y, z);
    }
    return true;
}

void SubMesh::getIndices(std::vector<unsigned int>& outIndices) const
{
    outIndices.clear();
    if (indexData && indexData->indexBuffer)
    {
        const unsigned char* base = static_cast<const unsigned char*>(indexData->indexBuffer->getShadowData());
        outIndices.reserve(indexData->indexCount);
        if (indexData->indexBuffer->getType() == HardwareIndexBuffer::IT_16BIT)
        {
            const unsigned short* idx = reinterpret_cast<const unsigned short*>(base) + indexData->indexStart;
            for (size_t i = 0; i < indexData->indexCount; ++i) outIndices.push_back(idx[i]);
        }
        else
        {
            const unsigned int* idx = reinterpret_cast<const unsigned int*>(base) + indexData->indexStart;
            for (size_t i = 0; i < indexData->indexCount; ++i) outIndices.push_back(idx[i]);
        }
    }
    else if (vertexData)
    {
        outIndices.reserve(vertexData->vertexCount);
        for (size_t i = 0; i < vertexData->vertexCount; ++i)
            outIndices.push_back(static_cast<unsigned int>(i));
    }
}

BoundingBox SubMesh::getBoundingBox() const
{
    std::vector<Vec3> positions;
    getPositions(positions);
    BoundingBox box;
    for (const Vec3& p : positions) box.Merge(p, p);
    return box;
}

BoundingBox Mesh::getBoundingBox() const
{
    BoundingBox box;
    for (SubMesh* s : mSubMeshes) box.Merge(s->getBoundingBox());
    return box;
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
