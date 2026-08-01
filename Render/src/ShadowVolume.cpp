#include "Aurora/ShadowVolume.h"
#include "Aurora/Mesh.h"
#include "Aurora/HardwareBuffer.h"
#include "Aurora/Log.h"
#include <map>
#include <utility>
#include <tuple>
#include <cstdint>
#include <cmath>

namespace Aurora
{

bool ShadowEdgeList::build(SubMesh* sm)
{
    mPositions.clear();
    mEdges.clear();

    if (!sm || !sm->vertexData || !sm->indexData)
    {
        Log::error("ShadowEdgeList::build: null submesh data");
        return false;
    }

    VertexData* vd = sm->vertexData;
    IndexData*  id = sm->indexData;

    if (!vd->vertexBufferBinding || !id->indexBuffer)
    {
        Log::error("ShadowEdgeList::build: missing buffers");
        return false;
    }

    if (id->indexBuffer->getType() != HardwareIndexBuffer::IT_16BIT)
    {
        Log::error("ShadowEdgeList::build: only IT_16BIT indices supported");
        return false;
    }

    // --- Read positions (assume VES_POSITION = float3 at byte offset 0) ---
    HardwareVertexBuffer* vb = vd->vertexBufferBinding->getBuffer(0);
    if (!vb) { Log::error("ShadowEdgeList::build: no buffer at slot 0"); return false; }

    const size_t stride    = vb->getVertexSize();
    const size_t vertCount = vd->vertexCount;
    const uint8_t* vbData  = static_cast<const uint8_t*>(vb->getShadowData());

    mPositions.resize(vertCount);
    for (size_t i = 0; i < vertCount; ++i)
    {
        const float* p = reinterpret_cast<const float*>(vbData + i * stride);
        mPositions[i] = Vec3(p[0], p[1], p[2]);
    }

    // --- Read indices ---
    const uint16_t* idx = static_cast<const uint16_t*>(id->indexBuffer->getShadowData());
    const size_t triCount = id->indexCount / 3;

    // --- Compute per-triangle face normals ---
    std::vector<Vec3> triNormals(triCount);
    for (size_t t = 0; t < triCount; ++t)
    {
        const Vec3& a = mPositions[idx[t*3+0]];
        const Vec3& b = mPositions[idx[t*3+1]];
        const Vec3& c = mPositions[idx[t*3+2]];
        Vec3 n = Vec3::Cross(b - a, c - a);
        float len = sqrtf(n.x*n.x + n.y*n.y + n.z*n.z);
        if (len > 1e-7f) n = n * (1.0f / len);
        triNormals[t] = n;
    }

    // --- Weld vertices by position ---
    // Boxes/flat-shaded meshes duplicate vertex positions per-face (for distinct
    // per-face normals), so matching adjacency by raw index would treat every
    // face boundary as an open/degenerate edge (always-silhouette). Match by
    // quantized position instead so shared physical edges are found correctly.
    auto quantize = [](float f) -> int64_t { return (int64_t)std::llround(f * 4096.0); };
    std::map<std::tuple<int64_t,int64_t,int64_t>, int> posToCanonical;
    std::vector<int> canonical(vertCount);
    for (size_t i = 0; i < vertCount; ++i)
    {
        auto key = std::make_tuple(quantize(mPositions[i].x), quantize(mPositions[i].y), quantize(mPositions[i].z));
        auto it = posToCanonical.find(key);
        if (it == posToCanonical.end()) { posToCanonical[key] = (int)i; canonical[i] = (int)i; }
        else canonical[i] = it->second;
    }

    // --- Build edge map ---
    // key: (min(v0,v1), max(v0,v1)) using canonical (welded) vertex indices
    // value: {tri0_idx, v0_direction_in_tri0, tri1_idx}
    struct EdgeRec
    {
        int tri0 = -1, tri1 = -1;
        int v0 = -1, v1 = -1; // direction as traversed by tri0
    };
    std::map<std::pair<int,int>, EdgeRec> edgeMap;

    for (size_t t = 0; t < triCount; ++t)
    {
        for (int e = 0; e < 3; ++e)
        {
            int a = canonical[idx[t*3 + e]];
            int b = canonical[idx[t*3 + (e+1)%3]];
            auto key = std::make_pair(std::min(a,b), std::max(a,b));
            EdgeRec& rec = edgeMap[key];
            if (rec.tri0 == -1)
            {
                rec.tri0 = (int)t;
                rec.v0   = a;  // direction in tri0: a→b
                rec.v1   = b;
            }
            else if (rec.tri1 == -1)
            {
                rec.tri1 = (int)t;
            }
            // (>2 triangles per edge = non-manifold; silently ignore extra)
        }
    }

    // --- Convert map to edge list ---
    mEdges.reserve(edgeMap.size());
    for (const auto& kv : edgeMap)
    {
        const EdgeRec& rec = kv.second;
        if (rec.tri0 == -1) continue; // should not happen

        Edge e;
        e.v0        = rec.v0;
        e.v1        = rec.v1;
        e.n0        = triNormals[rec.tri0];
        e.degenerate = (rec.tri1 == -1);
        e.n1        = e.degenerate ? Vec3(0,0,0) : triNormals[rec.tri1];
        mEdges.push_back(e);
    }

    // --- Store triangle list + normals for cap generation ---
    mTris.resize(triCount);
    mTriNormals.resize(triCount);
    for (size_t t = 0; t < triCount; ++t)
    {
        mTris[t] = { (int)idx[t*3+0], (int)idx[t*3+1], (int)idx[t*3+2] };
        mTriNormals[t] = triNormals[t];
    }

    Log::info("ShadowEdgeList: %zu verts, %zu triangles, %zu edges",
        mPositions.size(), triCount, mEdges.size());
    return true;
}

int ShadowEdgeList::buildVolume(const Vec3& lightModelSpace, float extrudeDistance,
                                std::vector<Vec3>& outVerts)
{
    outVerts.clear();

    for (const Edge& e : mEdges)
    {
        const Vec3& p0 = mPositions[e.v0];
        const Vec3& p1 = mPositions[e.v1];

        // Classify adjacent triangles as facing or not facing the light.
        // dot(normal, lightDir_from_surface) > 0  →  facing light
        bool lit0 = Vec3::Dot(e.n0, lightModelSpace - p0) > 0.0f;
        bool lit1 = e.degenerate ? false
                                 : (Vec3::Dot(e.n1, lightModelSpace - p0) > 0.0f);

        // Silhouette: one side lit, other not (or degenerate boundary = always include)
        if (lit0 == lit1 && !e.degenerate) continue;

        // Extruded vertices: push away from light
        auto extrudeVert = [&](const Vec3& v) -> Vec3 {
            Vec3 dir = v - lightModelSpace;
            float len = sqrtf(dir.x*dir.x + dir.y*dir.y + dir.z*dir.z);
            if (len < 1e-6f) return v + Vec3(0, extrudeDistance, 0);
            return v + dir * (extrudeDistance / len);
        };

        Vec3 q0 = extrudeVert(p0);
        Vec3 q1 = extrudeVert(p1);

        // Winding: shadow volume wall is CCW from the lit side.
        // If tri0 is lit (traverses v0→v1 as CCW), wall quad = p0, p1, q1, q0.
        // If tri1 is lit (traverses v1→v0 as CCW), wall quad = p1, p0, q0, q1.
        Vec3 A, B, C, D;
        if (lit0)
        {
            A = p0; B = p1; C = q1; D = q0;
        }
        else
        {
            A = p1; B = p0; C = q0; D = q1;
        }

        // Triangle 1: A, B, C
        outVerts.push_back(A);
        outVerts.push_back(B);
        outVerts.push_back(C);
        // Triangle 2: A, C, D
        outVerts.push_back(A);
        outVerts.push_back(C);
        outVerts.push_back(D);
    }

    return (int)outVerts.size();
}

int ShadowEdgeList::buildVolumeGPU(const Vec3& lightModelSpace,
                                    std::vector<Vec4>& outVerts,
                                    bool zfail)
{
    outVerts.clear();

    // Classify triangles as facing or not facing the light
    std::vector<bool> litFace(mTris.size());
    for (size_t t = 0; t < mTris.size(); ++t)
    {
        const Vec3& p = mPositions[mTris[t].i0];
        litFace[t] = Vec3::Dot(mTriNormals[t], lightModelSpace - p) > 0.0f;
    }

    // --- Side walls ---
    for (const Edge& e : mEdges)
    {
        const Vec3& p0 = mPositions[e.v0];
        const Vec3& p1 = mPositions[e.v1];

        bool lit0 = Vec3::Dot(e.n0, lightModelSpace - p0) > 0.0f;
        bool lit1 = e.degenerate ? false
                                 : (Vec3::Dot(e.n1, lightModelSpace - p0) > 0.0f);
        if (lit0 == lit1 && !e.degenerate) continue;

        // Quad: near edge (w=1) + far edge (w=0). The edge is stored in tri0's
        // traversal order, which is CCW seen from outside the mesh; sweeping it
        // in that same order away from the light yields a quad whose normal
        // points INTO the volume, i.e. the opposite of the caps (which inherit
        // the mesh's outward winding). Mixing the two made z-fail count front
        // and back faces with the wrong sign - the stencil went negative, which
        // a closed volume can never do with the camera outside it, and casters
        // came out flagged as shadowing themselves. Sweep the edge backwards so
        // the walls face outward like the caps do.
        Vec4 A, B, C, D;
        if (lit0) {
            A = Vec4(p1, 1); B = Vec4(p0, 1); C = Vec4(p0, 0); D = Vec4(p1, 0);
        } else {
            A = Vec4(p0, 1); B = Vec4(p1, 1); C = Vec4(p1, 0); D = Vec4(p0, 0);
        }
        outVerts.push_back(A); outVerts.push_back(B); outVerts.push_back(C);
        outVerts.push_back(A); outVerts.push_back(C); outVerts.push_back(D);
    }

    // --- Light cap (lit triangles with w=1, closes near end toward light) ---
    // --- Dark cap  (lit triangles with w=0, reversed winding, closes far end) ---
    // z-pass needs neither: it counts crossings in front of the fragment, so
    // an open-ended volume is fine, and skipping the light cap also skips the
    // coplanar-with-the-caster depth tie that z-fail has to fight.
    if (!zfail) return (int)outVerts.size();

    for (size_t t = 0; t < mTris.size(); ++t)
    {
        if (!litFace[t]) continue;
        const Vec4 v0(mPositions[mTris[t].i0], 1);
        const Vec4 v1(mPositions[mTris[t].i1], 1);
        const Vec4 v2(mPositions[mTris[t].i2], 1);

        // Light cap: same winding as the mesh face (CCW toward light = outward from volume)
        outVerts.push_back(v0); outVerts.push_back(v1); outVerts.push_back(v2);

        // Dark cap: reversed winding + w=0 (extruded to infinity)
        outVerts.push_back(Vec4(v2.x,v2.y,v2.z,0));
        outVerts.push_back(Vec4(v1.x,v1.y,v1.z,0));
        outVerts.push_back(Vec4(v0.x,v0.y,v0.z,0));
    }

    return (int)outVerts.size();
}

} // namespace Aurora
