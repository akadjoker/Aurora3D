/** ****************************************************************************
  MeshManager mesh-authoring utilities implementation (normals, tangents,
  permanent vertex transforms). See Mesh.h for the API doc comments.
**************************************************************************** */
#include "Aurora/Mesh.h"
#include <cstring>
#include <vector>

namespace Aurora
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
    if (!findElement(vd, VES_TANGENT, 0, tanElem, tanBuf)) return false;
    if (!findElement(vd, VES_TEXTURE_COORDINATES, 0, uvElem, uvBuf)) return false;
    if (!findElement(vd, VES_NORMAL, 0, normElem, normBuf)) return false;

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

    std::vector<Vec3> tangents(positions.size(), Vec3(0.0f, 0.0f, 0.0f));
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
        tangents[ia] = tangents[ia] + tangent;
        tangents[ib] = tangents[ib] + tangent;
        tangents[ic] = tangents[ic] + tangent;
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
            // Handedness: -1 if the bitangent would point the "wrong" way.
            Vec3 bitangent = n.cross(t);
            out[3] = (bitangent.dot(tangents[i].cross(n)) < 0.0f) ? -1.0f : 1.0f;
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

} // namespace Aurora
