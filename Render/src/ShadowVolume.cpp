#include "Aurora/ShadowVolume.h"
#include "Aurora/Mesh.h"
#include "Aurora/HardwareBuffer.h"
#include "Aurora/Log.h"

#include <vector>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <algorithm> // Necessário para std::sort e std::min/max

namespace Aurora
{

namespace
{
    static constexpr float kNormalEpsilonSq = 1e-14f;
    static constexpr double kWeldScale = 4096.0;

    static float lengthSq(const Vec3& v)
    {
        return v.x * v.x + v.y * v.y + v.z * v.z;
    }

    static int64_t quantizePosition(float v)
    {
        return static_cast<int64_t>(
            std::llround(static_cast<double>(v) * kWeldScale)
        );
    }

    // Estruturas auxiliares para ordenação em bloco contíguo
    struct QuantizedVertex
    {
        int64_t x, y, z;
        int originalIndex;

        bool operator<(const QuantizedVertex& other) const
        {
            if (x != other.x) return x < other.x;
            if (y != other.y) return y < other.y;
            return z < other.z;
        }

        bool operator==(const QuantizedVertex& other) const
        {
            return x == other.x && y == other.y && z == other.z;
        }
    };

    struct TempEdge
    {
        int minV, maxV;
        int v0, v1;
        int shadowTri;

        bool operator<(const TempEdge& other) const
        {
            if (minV != other.minV) return minV < other.minV;
            return maxV < other.maxV;
        }
    };
}


bool ShadowEdgeList::build(SubMesh* sm)
{
    mPositions.clear();
    mEdges.clear();
    mTris.clear();
    mTriNormals.clear();
    mClosed = false;

    if (!sm || !sm->vertexData || !sm->indexData)
    {
        Log::error("ShadowEdgeList::build: null submesh data");
        return false;
    }

    VertexData* vd = sm->vertexData;
    IndexData* id = sm->indexData;

    if (!vd->vertexBufferBinding || !id->indexBuffer)
    {
        Log::error("ShadowEdgeList::build: missing vertex or index buffer");
        return false;
    }

    if (id->indexBuffer->getType() != HardwareIndexBuffer::IT_16BIT)
    {
        Log::error("ShadowEdgeList::build: only IT_16BIT indices supported");
        return false;
    }

    if ((id->indexCount % 3) != 0)
    {
        Log::error("ShadowEdgeList::build: index count is not divisible by 3");
        return false;
    }

    HardwareVertexBuffer* vb = vd->vertexBufferBinding->getBuffer(0);
    if (!vb)
    {
        Log::error("ShadowEdgeList::build: no vertex buffer in slot 0");
        return false;
    }

    const size_t stride = vb->getVertexSize();
    const size_t vertCount = vd->vertexCount;
    const size_t indexCount = id->indexCount;
    const size_t triCount = indexCount / 3;

    if (stride < sizeof(float) * 3)
    {
        Log::error("ShadowEdgeList::build: vertex stride is smaller than float3");
        return false;
    }

    const uint8_t* vbData =
        static_cast<const uint8_t*>(vb->getShadowData());

    const uint8_t* ibData =
        static_cast<const uint8_t*>(id->indexBuffer->getShadowData());

    if (!vbData || !ibData)
    {
        Log::error("ShadowEdgeList::build: missing shadow buffer data");
        return false;
    }

    // Read positions safely. memcpy avoids alignment/aliasing assumptions.
    mPositions.resize(vertCount);

    for (size_t i = 0; i < vertCount; ++i)
    {
        float p[3];

        std::memcpy(
            p,
            vbData + i * stride,
            sizeof(p)
        );

        mPositions[i] = Vec3(p[0], p[1], p[2]);
    }

    // Read indices safely.
    std::vector<uint16_t> indices(indexCount);

    for (size_t i = 0; i < indexCount; ++i)
    {
        std::memcpy(
            &indices[i],
            ibData + i * sizeof(uint16_t),
            sizeof(uint16_t)
        );

        if (indices[i] >= vertCount)
        {
            Log::error(
                "ShadowEdgeList::build: index %zu (%u) is outside vertex range [0, %zu)",
                i,
                static_cast<unsigned>(indices[i]),
                vertCount
            );

            mPositions.clear();
            return false;
        }
    }

    // --- Fast Vertex Welding (O(N log N) e sem alocações dinâmicas de nós) ---
    std::vector<QuantizedVertex> qverts(vertCount);
    for (size_t i = 0; i < vertCount; ++i)
    {
        qverts[i].x = quantizePosition(mPositions[i].x);
        qverts[i].y = quantizePosition(mPositions[i].y);
        qverts[i].z = quantizePosition(mPositions[i].z);
        qverts[i].originalIndex = static_cast<int>(i);
    }

    std::sort(qverts.begin(), qverts.end());

    std::vector<int> canonical(vertCount);
    if (vertCount > 0)
    {
        canonical[qverts[0].originalIndex] = qverts[0].originalIndex;
        int currentCanon = qverts[0].originalIndex;
        
        for (size_t i = 1; i < vertCount; ++i)
        {
            if (qverts[i] == qverts[i - 1])
            {
                canonical[qverts[i].originalIndex] = currentCanon;
            }
            else
            {
                currentCanon = qverts[i].originalIndex;
                canonical[qverts[i].originalIndex] = currentCanon;
            }
        }
    }

    // Map original source triangle index to compact valid-triangle index.
    std::vector<int> sourceTriToShadowTri(triCount, -1);
    size_t degenerateTriangleCount = 0;

    mTris.reserve(triCount);
    mTriNormals.reserve(triCount);

    for (size_t t = 0; t < triCount; ++t)
    {
        const int i0 = static_cast<int>(indices[t * 3 + 0]);
        const int i1 = static_cast<int>(indices[t * 3 + 1]);
        const int i2 = static_cast<int>(indices[t * 3 + 2]);

        const Vec3& a = mPositions[i0];
        const Vec3& b = mPositions[i1];
        const Vec3& c = mPositions[i2];

        Vec3 normal = Vec3::Cross(b - a, c - a);
        const float normalLenSq = lengthSq(normal);

        if (normalLenSq <= kNormalEpsilonSq)
        {
            ++degenerateTriangleCount;
            continue;
        }

        normal = normal * (1.0f / std::sqrt(normalLenSq));

        sourceTriToShadowTri[t] = static_cast<int>(mTris.size());
        mTris.push_back({ i0, i1, i2 });
        mTriNormals.push_back(normal);
    }

    if (mTris.empty())
    {
        Log::error("ShadowEdgeList::build: mesh contains no valid triangles");
        mPositions.clear();
        return false;
    }

    // --- Fast Edge Extraction (O(E log E)) ---
    std::vector<TempEdge> tempEdges;
    tempEdges.reserve(mTris.size() * 3);

    for (size_t sourceTri = 0; sourceTri < triCount; ++sourceTri)
    {
        const int shadowTri = sourceTriToShadowTri[sourceTri];
        if (shadowTri < 0)
            continue;

        for (int edge = 0; edge < 3; ++edge)
        {
            const int sourceA = static_cast<int>(indices[sourceTri * 3 + edge]);
            const int sourceB = static_cast<int>(indices[sourceTri * 3 + ((edge + 1) % 3)]);

            const int a = canonical[sourceA];
            const int b = canonical[sourceB];

            if (a == b)
                continue;

            TempEdge te;
            te.minV = std::min(a, b);
            te.maxV = std::max(a, b);
            te.v0 = a;
            te.v1 = b;
            te.shadowTri = shadowTri;
            tempEdges.push_back(te);
        }
    }

    std::sort(tempEdges.begin(), tempEdges.end());

    mEdges.reserve(tempEdges.size() / 2);

    size_t boundaryEdgeCount = 0;
    size_t nonManifoldEdgeCount = 0;

    // Iteração linear agrupa as meias-arestas
    for (size_t i = 0; i < tempEdges.size(); )
    {
        size_t j = i + 1;
        while (j < tempEdges.size() && tempEdges[j].minV == tempEdges[i].minV && tempEdges[j].maxV == tempEdges[i].maxV)
        {
            j++;
        }

        const size_t edgeFaceCount = j - i;
        
        Edge finalEdge;
        finalEdge.v0 = tempEdges[i].v0;
        finalEdge.v1 = tempEdges[i].v1;
        finalEdge.tri0 = tempEdges[i].shadowTri;

        if (edgeFaceCount == 1)
        {
            finalEdge.tri1 = -1;
            finalEdge.boundary = true;
            ++boundaryEdgeCount;
        }
        else
        {
            finalEdge.tri1 = tempEdges[i + 1].shadowTri;
            finalEdge.boundary = false;
            
            if (edgeFaceCount > 2)
            {
                ++nonManifoldEdgeCount;
            }
        }

        mEdges.push_back(finalEdge);
        i = j; // Avança para a próxima aresta única
    }

    mClosed = (boundaryEdgeCount == 0 && nonManifoldEdgeCount == 0);

    if (degenerateTriangleCount > 0)
    {
        Log::info(
            "ShadowEdgeList: ignored %zu degenerate triangles",
            degenerateTriangleCount
        );
    }

    if (boundaryEdgeCount > 0)
    {
        Log::info(
            "ShadowEdgeList: %zu boundary edges found; z-fail disabled",
            boundaryEdgeCount
        );
    }

    if (nonManifoldEdgeCount > 0)
    {
        Log::info(
            "ShadowEdgeList: %zu non-manifold edges found; z-fail disabled",
            nonManifoldEdgeCount
        );
    }

    Log::info(
        "ShadowEdgeList: %zu verts, %zu valid triangles, %zu edges, closed=%s",
        mPositions.size(),
        mTris.size(),
        mEdges.size(),
        mClosed ? "true" : "false"
    );

    return true;
}


int ShadowEdgeList::buildVolume(const Vec3& lightModelSpace,
                                float extrudeDistance,
                                std::vector<Vec3>& outVerts)
{
    outVerts.clear();

    if (mPositions.empty() || mTris.empty() || mEdges.empty())
        return 0;

    if (extrudeDistance <= 0.0f)
        return 0;

    std::vector<uint8_t> litFace(mTris.size(), 0);

    for (size_t t = 0; t < mTris.size(); ++t)
    {
        const Vec3& p0 = mPositions[mTris[t].i0];

        litFace[t] =
            Vec3::Dot(mTriNormals[t], lightModelSpace - p0) > 0.0f;
    }

    outVerts.reserve(mEdges.size() * 6);

    auto extrudeVertex =
        [&](const Vec3& p) -> Vec3
    {
        Vec3 dir = p - lightModelSpace;
        const float lenSq = lengthSq(dir);

        if (lenSq <= 1e-12f)
            return p + Vec3(0.0f, extrudeDistance, 0.0f);

        return p + dir * (extrudeDistance / std::sqrt(lenSq));
    };

    for (const Edge& edge : mEdges)
    {
        const bool lit0 = litFace[edge.tri0] != 0;
        const bool lit1 = edge.boundary
            ? false
            : (litFace[edge.tri1] != 0);

        if (!edge.boundary && lit0 == lit1)
            continue;

        const Vec3& p0 = mPositions[edge.v0];
        const Vec3& p1 = mPositions[edge.v1];

        const Vec3 q0 = extrudeVertex(p0);
        const Vec3 q1 = extrudeVertex(p1);

        Vec3 a;
        Vec3 b;
        Vec3 c;
        Vec3 d;

        // Outward winding. This matches buildVolumeGPU().
        if (lit0)
        {
            a = p1;
            b = p0;
            c = q0;
            d = q1;
        }
        else
        {
            a = p0;
            b = p1;
            c = q1;
            d = q0;
        }

        outVerts.push_back(a);
        outVerts.push_back(b);
        outVerts.push_back(c);

        outVerts.push_back(a);
        outVerts.push_back(c);
        outVerts.push_back(d);
    }

    return static_cast<int>(outVerts.size());
}


int ShadowEdgeList::buildVolumeGPU(const Vec3& lightModelSpace,
                                   std::vector<Vec4>& outVerts,
                                   bool zfail)
{
    outVerts.clear();

    if (mPositions.empty() || mTris.empty() || mEdges.empty())
        return 0;

    // A z-fail volume must be closed. Open boundaries or non-manifold edges
    // make stencil parity/counting unreliable.
    if (zfail && !mClosed)
    {
        Log::error(
            "ShadowEdgeList::buildVolumeGPU: z-fail requested for non-closed mesh"
        );

        return 0;
    }

    std::vector<uint8_t> litFace(mTris.size(), 0);

    for (size_t t = 0; t < mTris.size(); ++t)
    {
        const Vec3& p0 = mPositions[mTris[t].i0];

        litFace[t] =
            Vec3::Dot(mTriNormals[t], lightModelSpace - p0) > 0.0f;
    }

    const size_t maxVertexCount =
        mEdges.size() * 6 +
        (zfail ? mTris.size() * 6 : 0);

    outVerts.reserve(maxVertexCount);

    // Silhouette side walls.
    for (const Edge& edge : mEdges)
    {
        const bool lit0 = litFace[edge.tri0] != 0;
        const bool lit1 = edge.boundary
            ? false
            : (litFace[edge.tri1] != 0);

        if (!edge.boundary && lit0 == lit1)
            continue;

        const Vec3& p0 = mPositions[edge.v0];
        const Vec3& p1 = mPositions[edge.v1];

        Vec4 a;
        Vec4 b;
        Vec4 c;
        Vec4 d;

        // Outward-facing wall winding.
        //
        // w=1: regular model-space position.
        // w=0: shader converts xyz-light into a homogeneous direction
        //      and therefore extrudes the far edge to infinity.
        if (lit0)
        {
            a = Vec4(p1, 1.0f);
            b = Vec4(p0, 1.0f);
            c = Vec4(p0, 0.0f);
            d = Vec4(p1, 0.0f);
        }
        else
        {
            a = Vec4(p0, 1.0f);
            b = Vec4(p1, 1.0f);
            c = Vec4(p1, 0.0f);
            d = Vec4(p0, 0.0f);
        }

        outVerts.push_back(a);
        outVerts.push_back(b);
        outVerts.push_back(c);

        outVerts.push_back(a);
        outVerts.push_back(c);
        outVerts.push_back(d);
    }

    // z-pass needs only side walls.
    if (!zfail)
        return static_cast<int>(outVerts.size());

    // Near/light cap and far/dark cap.
    //
    // Only light-facing triangles belong to the caps. Near cap preserves mesh
    // winding; far cap reverses winding because it is viewed from the other
    // side of the closed shadow volume.
    for (size_t t = 0; t < mTris.size(); ++t)
    {
        if (!litFace[t])
            continue;

        const Tri& tri = mTris[t];

        const Vec3& p0 = mPositions[tri.i0];
        const Vec3& p1 = mPositions[tri.i1];
        const Vec3& p2 = mPositions[tri.i2];

        // Near cap.
        outVerts.push_back(Vec4(p0, 1.0f));
        outVerts.push_back(Vec4(p1, 1.0f));
        outVerts.push_back(Vec4(p2, 1.0f));

        // Far cap, reversed winding.
        outVerts.push_back(Vec4(p2, 0.0f));
        outVerts.push_back(Vec4(p1, 0.0f));
        outVerts.push_back(Vec4(p0, 0.0f));
    }

    return static_cast<int>(outVerts.size());
}

} // namespace Aurora