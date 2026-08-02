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
    if (mBoundsCached) return mCachedBounds;

    std::vector<Vec3> positions;
    getPositions(positions);
    if (positions.empty()) return BoundingBox();

    // Accumulate directly instead of BoundingBox::Merge(p, p): Merge treats
    // a min==max box as "empty" and replaces rather than expands, so a
    // point-by-point Merge loop only ever keeps the last vertex.
    Vec3 mn = positions[0], mx = positions[0];
    for (const Vec3& p : positions)
    {
        if (p.x < mn.x) mn.x = p.x; if (p.y < mn.y) mn.y = p.y; if (p.z < mn.z) mn.z = p.z;
        if (p.x > mx.x) mx.x = p.x; if (p.y > mx.y) mx.y = p.y; if (p.z > mx.z) mx.z = p.z;
    }
    mCachedBounds = BoundingBox(mn, mx);
    mBoundsCached = true;
    return mCachedBounds;
}

BoundingBox Mesh::getBoundingBox() const
{
    BoundingBox box;
    for (SubMesh* s : mSubMeshes) box.Merge(s->getBoundingBox());
    return box;
}

} // namespace Aurora
