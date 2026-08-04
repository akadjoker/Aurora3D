/** ****************************************************************************
  MeshManager mesh-authoring utilities implementation (normals, tangents,
  permanent vertex transforms). See MeshManager.h for the API doc comments.
**************************************************************************** */
#include "Aurora/Scene/MeshManager.h"
#include "Aurora/HardwareBuffer.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace Aurora
{
namespace Scene
{

namespace
{
    bool findElement(VertexData* vd, VertexElementSemantic semantic, unsigned short index,
                      const VertexElement*& outElem, HardwareVertexBuffer*& outBuf)
    {
        outElem = nullptr;
        outBuf = nullptr;
        if (!vd) return false;

        for (const auto& e : vd->vertexDeclaration->getElements())
        {
            if (e.semantic == semantic && e.index == index)
            {
                HardwareVertexBuffer* buf = vd->vertexBufferBinding->getBuffer(e.source);
                if (!buf) return false;
                outElem = &e;
                outBuf = buf;
                return true;
            }
        }
        return false;
    }

    // Reads 2 or 3 floats starting at the given element's offset for vertex i.
    Vec3 readVec(const unsigned char* base, size_t vertexSize, size_t vertexStart,
                 const VertexElement* elem, size_t i, int components)
    {
        const unsigned char* v = base + (vertexStart + i) * vertexSize + elem->offset;
        float f[3] = {0.0f, 0.0f, 0.0f};
        std::memcpy(f, v, sizeof(float) * components);
        return Vec3(f[0], f[1], components >= 3 ? f[2] : 0.0f);
    }
}

bool MeshManager::generateNormals(SubMesh* subMesh)
{
    if (!subMesh || !subMesh->vertexData) return false;

    const VertexElement* normElem = nullptr;
    HardwareVertexBuffer* normBuf = nullptr;
    if (!findElement(subMesh->vertexData, VES_NORMAL, 0, normElem, normBuf)) return false;

    std::vector<Vec3> positions;
    if (!subMesh->getPositions(positions)) return false;
    std::vector<unsigned int> indices;
    subMesh->getIndices(indices);

    std::vector<Vec3> normals(positions.size(), Vec3(0.0f, 0.0f, 0.0f));
    for (size_t i = 0; i + 2 < indices.size(); i += 3)
    {
        unsigned int ia = indices[i], ib = indices[i + 1], ic = indices[i + 2];
        if (ia >= positions.size() || ib >= positions.size() || ic >= positions.size()) continue;

        Vec3 e1 = positions[ib] - positions[ia];
        Vec3 e2 = positions[ic] - positions[ia];
        Vec3 faceNormal = e1.cross(e2); // area-weighted: longer edges -> bigger contribution
        normals[ia] = normals[ia] + faceNormal;
        normals[ib] = normals[ib] + faceNormal;
        normals[ic] = normals[ic] + faceNormal;
    }

    normBuf->lock();
    unsigned char* base = static_cast<unsigned char*>(normBuf->getDataPtr());
    size_t vsize = normBuf->getVertexSize();
    for (size_t i = 0; i < normals.size(); ++i)
    {
        Vec3 n = normals[i].normalized();
        unsigned char* v = base + (subMesh->vertexData->vertexStart + i) * vsize + normElem->offset;
        std::memcpy(v, &n.x, sizeof(float) * 3);
    }
    normBuf->unlock();
    return true;
}

bool MeshManager::generateTangents(SubMesh* subMesh)
{
    if (!subMesh || !subMesh->vertexData) return false;

    VertexData* vd = subMesh->vertexData;
    const VertexElement* tanElem = nullptr; HardwareVertexBuffer* tanBuf = nullptr;
    const VertexElement* uvElem = nullptr;  HardwareVertexBuffer* uvBuf = nullptr;
    const VertexElement* normElem = nullptr; HardwareVertexBuffer* normBuf = nullptr;
    if (!findElement(vd, VES_TEXTURE_COORDINATES, 0, uvElem, uvBuf)) return false;
    if (!findElement(vd, VES_NORMAL, 0, normElem, normBuf)) return false;

    if (!findElement(vd, VES_TANGENT, 0, tanElem, tanBuf))
    {
        // Tangents are derived data. Keep imported/interleaved source data
        // untouched and add one compact stream rather than rebuilding the
        // whole mesh just to append 16 bytes per vertex.
        unsigned short tangentSource = 0;
        while (vd->vertexBufferBinding->getBuffer(tangentSource))
            ++tangentSource;
        tanBuf = new HardwareVertexBuffer(sizeof(float) * 4, vd->vertexCount, HBU_STATIC);
        vd->vertexBufferBinding->setBinding(tangentSource, tanBuf);
        vd->vertexDeclaration->addElement(
            tangentSource, 0, VET_FLOAT4, VES_TANGENT, 0);

        // A declaration/binding change invalidates the cached VAO. This
        // normally runs before first render, but runtime mesh tools are also
        // allowed to generate tangents after a mesh has already been drawn.
        if (vd->mVAO)
        {
            glDeleteVertexArrays(1, &vd->mVAO);
            vd->mVAO = 0;
        }
        vd->mVaoFailed = false;

        if (!findElement(vd, VES_TANGENT, 0, tanElem, tanBuf))
            return false;
    }

    std::vector<Vec3> positions;
    if (!subMesh->getPositions(positions)) return false;
    std::vector<unsigned int> indices;
    subMesh->getIndices(indices);

    const unsigned char* uvBase = static_cast<const unsigned char*>(uvBuf->getShadowData());
    const unsigned char* normBase = static_cast<const unsigned char*>(normBuf->getShadowData());
    int uvComponents = uvElem->getComponentCount();
    size_t uvVertexSize = uvBuf->getVertexSize();
    size_t normVertexSize = normBuf->getVertexSize();

    std::vector<Vec3> uvs(positions.size());
    std::vector<Vec3> normals(positions.size());
    for (size_t i = 0; i < positions.size(); ++i)
    {
        uvs[i] = readVec(uvBase, uvVertexSize, vd->vertexStart, uvElem, i, uvComponents);
        normals[i] = readVec(normBase, normVertexSize, vd->vertexStart, normElem, i, 3);
    }

    // Lengyel's method: both tangent AND bitangent come straight out of the
    // same UV-edge equations (bitangent just swaps which du/dv term pairs
    // with which edge) - accumulating a REAL per-triangle bitangent here is
    // what handedness needs; deriving a stand-in from cross(tangent, normal)
    // (a previous version of this function did that) throws away exactly the
    // UV-mirroring information handedness exists to capture, since crossing
    // any tangent with the normal always returns *a* perpendicular vector
    // regardless of UV winding - it can't tell a mirrored UV island from a
    // normal one. That bug read as "wrong-shaped" bump mapping on any mesh
    // with mirrored UVs (mirrored charts are extremely common on modular
    // kits - two variants of the same wall panel, etc).
    std::vector<Vec3> tangents(positions.size(), Vec3(0.0f, 0.0f, 0.0f));
    std::vector<Vec3> bitangents(positions.size(), Vec3(0.0f, 0.0f, 0.0f));
    for (size_t i = 0; i + 2 < indices.size(); i += 3)
    {
        unsigned int ia = indices[i], ib = indices[i + 1], ic = indices[i + 2];
        if (ia >= positions.size() || ib >= positions.size() || ic >= positions.size()) continue;

        Vec3 e1 = positions[ib] - positions[ia];
        Vec3 e2 = positions[ic] - positions[ia];
        float du1 = uvs[ib].x - uvs[ia].x, dv1 = uvs[ib].y - uvs[ia].y;
        float du2 = uvs[ic].x - uvs[ia].x, dv2 = uvs[ic].y - uvs[ia].y;

        float denom = du1 * dv2 - du2 * dv1;
        if (fabsf(denom) < 1e-8f) continue; // degenerate UVs, skip this triangle's contribution
        float r = 1.0f / denom;

        Vec3 tangent = (e1 * dv2 - e2 * dv1) * r;
        Vec3 bitangent = (e2 * du1 - e1 * du2) * r;
        tangents[ia] = tangents[ia] + tangent;
        tangents[ib] = tangents[ib] + tangent;
        tangents[ic] = tangents[ic] + tangent;
        bitangents[ia] = bitangents[ia] + bitangent;
        bitangents[ib] = bitangents[ib] + bitangent;
        bitangents[ic] = bitangents[ic] + bitangent;
    }

    tanBuf->lock();
    unsigned char* tanBase = static_cast<unsigned char*>(tanBuf->getDataPtr());
    size_t tanVertexSize = tanBuf->getVertexSize();
    int tanComponents = tanElem->getComponentCount();
    for (size_t i = 0; i < tangents.size(); ++i)
    {
        // Gram-Schmidt orthogonalize against the normal.
        const Vec3& n = normals[i];
        Vec3 t = tangents[i] - n * n.dot(tangents[i]);
        t = t.normalized();

        float out[4] = {t.x, t.y, t.z, 1.0f};
        if (tanComponents >= 4)
        {
            // Handedness: -1 if the real accumulated bitangent points
            // opposite cross(normal, tangent) - i.e. this vertex sits on a
            // mirrored UV island.
            out[3] = (n.cross(t).dot(bitangents[i]) < 0.0f) ? -1.0f : 1.0f;
        }

        unsigned char* v = tanBase + (vd->vertexStart + i) * tanVertexSize + tanElem->offset;
        std::memcpy(v, out, sizeof(float) * tanComponents);
    }
    tanBuf->unlock();
    return true;
}

bool MeshManager::transform(SubMesh* subMesh, const Mat4& m)
{
    if (!subMesh || !subMesh->vertexData) return false;
    VertexData* vd = subMesh->vertexData;

    const VertexElement* posElem = nullptr; HardwareVertexBuffer* posBuf = nullptr;
    if (!findElement(vd, VES_POSITION, 0, posElem, posBuf)) return false;

    Mat4 normalMat = Mat4::NormalMatrix(m);

    posBuf->lock();
    unsigned char* posBase = static_cast<unsigned char*>(posBuf->getDataPtr());
    size_t posVertexSize = posBuf->getVertexSize();
    for (size_t i = 0; i < vd->vertexCount; ++i)
    {
        unsigned char* v = posBase + (vd->vertexStart + i) * posVertexSize + posElem->offset;
        Vec3 p;
        std::memcpy(&p.x, v, sizeof(float) * 3);
        p = m * p;
        std::memcpy(v, &p.x, sizeof(float) * 3);
    }
    posBuf->unlock();

    const VertexElement* normElem = nullptr; HardwareVertexBuffer* normBuf = nullptr;
    if (findElement(vd, VES_NORMAL, 0, normElem, normBuf))
    {
        normBuf->lock();
        unsigned char* normBase = static_cast<unsigned char*>(normBuf->getDataPtr());
        size_t normVertexSize = normBuf->getVertexSize();
        for (size_t i = 0; i < vd->vertexCount; ++i)
        {
            unsigned char* v = normBase + (vd->vertexStart + i) * normVertexSize + normElem->offset;
            Vec3 n;
            std::memcpy(&n.x, v, sizeof(float) * 3);
            n = Mat4::TransformNormal(normalMat, n).normalized();
            std::memcpy(v, &n.x, sizeof(float) * 3);
        }
        normBuf->unlock();
    }

    const VertexElement* tanElem = nullptr; HardwareVertexBuffer* tanBuf = nullptr;
    if (findElement(vd, VES_TANGENT, 0, tanElem, tanBuf))
    {
        tanBuf->lock();
        unsigned char* tanBase = static_cast<unsigned char*>(tanBuf->getDataPtr());
        size_t tanVertexSize = tanBuf->getVertexSize();
        for (size_t i = 0; i < vd->vertexCount; ++i)
        {
            unsigned char* v = tanBase + (vd->vertexStart + i) * tanVertexSize + tanElem->offset;
            Vec3 t;
            std::memcpy(&t.x, v, sizeof(float) * 3);
            t = Mat4::TransformNormal(normalMat, t).normalized();
            std::memcpy(v, &t.x, sizeof(float) * 3);
        }
        tanBuf->unlock();
    }

    return true;
}

bool MeshManager::generateNormals(Mesh* mesh)
{
    if (!mesh) return false;
    bool ok = true;
    for (SubMesh* s : mesh->getSubMeshes()) ok = generateNormals(s) && ok;
    return ok;
}

bool MeshManager::generateTangents(Mesh* mesh)
{
    if (!mesh) return false;
    bool ok = true;
    for (SubMesh* s : mesh->getSubMeshes()) ok = generateTangents(s) && ok;
    return ok;
}

bool MeshManager::transform(Mesh* mesh, const Mat4& m)
{
    if (!mesh) return false;
    bool ok = true;
    for (SubMesh* s : mesh->getSubMeshes()) ok = transform(s, m) && ok;
    return ok;
}

bool MeshManager::invertFaces(SubMesh* subMesh)
{
    if (!subMesh || !subMesh->vertexData || !subMesh->indexData || !subMesh->indexData->indexBuffer)
        return false;

    VertexData* vd = subMesh->vertexData;

    const VertexElement* normElem = nullptr; HardwareVertexBuffer* normBuf = nullptr;
    if (findElement(vd, VES_NORMAL, 0, normElem, normBuf))
    {
        normBuf->lock();
        unsigned char* base = static_cast<unsigned char*>(normBuf->getDataPtr());
        size_t vsize = normBuf->getVertexSize();
        for (size_t i = 0; i < vd->vertexCount; ++i)
        {
            unsigned char* v = base + (vd->vertexStart + i) * vsize + normElem->offset;
            float n[3];
            std::memcpy(n, v, sizeof(float) * 3);
            n[0] = -n[0]; n[1] = -n[1]; n[2] = -n[2];
            std::memcpy(v, n, sizeof(float) * 3);
        }
        normBuf->unlock();
    }

    // Tangent handedness (w) is unaffected - only the tangent direction flips.
    const VertexElement* tanElem = nullptr; HardwareVertexBuffer* tanBuf = nullptr;
    if (findElement(vd, VES_TANGENT, 0, tanElem, tanBuf))
    {
        tanBuf->lock();
        unsigned char* base = static_cast<unsigned char*>(tanBuf->getDataPtr());
        size_t vsize = tanBuf->getVertexSize();
        for (size_t i = 0; i < vd->vertexCount; ++i)
        {
            unsigned char* v = base + (vd->vertexStart + i) * vsize + tanElem->offset;
            float t[3];
            std::memcpy(t, v, sizeof(float) * 3);
            t[0] = -t[0]; t[1] = -t[1]; t[2] = -t[2];
            std::memcpy(v, t, sizeof(float) * 3);
        }
        tanBuf->unlock();
    }

    // Reverse winding: swap the last two indices of every triangle.
    HardwareIndexBuffer* ib = subMesh->indexData->indexBuffer;
    size_t count = subMesh->indexData->indexCount;
    ib->lock();
    if (ib->getType() == HardwareIndexBuffer::IT_16BIT)
    {
        uint16_t* idx = static_cast<uint16_t*>(ib->getDataPtr());
        for (size_t i = 0; i + 2 < count; i += 3) std::swap(idx[i + 1], idx[i + 2]);
    }
    else
    {
        uint32_t* idx = static_cast<uint32_t*>(ib->getDataPtr());
        for (size_t i = 0; i + 2 < count; i += 3) std::swap(idx[i + 1], idx[i + 2]);
    }
    ib->unlock();
    return true;
}

bool MeshManager::invertFaces(Mesh* mesh)
{
    if (!mesh) return false;
    bool ok = true;
    for (SubMesh* s : mesh->getSubMeshes()) ok = invertFaces(s) && ok;
    return ok;
}

} // namespace Scene
} // namespace Aurora
