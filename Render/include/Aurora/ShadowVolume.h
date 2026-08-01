
#pragma once
#include "Aurora/Math.h"
#include <vector>

namespace Aurora { class SubMesh; }

namespace Aurora
{

class ShadowEdgeList
{
public:
    // Build edge list from SubMesh.  SubMesh must have VES_POSITION at offset 0
    // (float3) and a 16-bit index buffer.  Returns false on failure.
    bool build(SubMesh* sm);

    // z-pass helper (no caps needed, simple but breaks when camera inside volume).
    int buildVolume(const Vec3& lightModelSpace, float extrudeDistance,
                    std::vector<Vec3>& outVerts);

    // GPU-extruded volume. Output is Vec4: xyz=pos in model space,
    // w=1.0 keep / w=0.0 extrude. Use with sv.vert, which turns w=0 into a
    // homogeneous direction so the GPU extrudes it to infinity.
    //
    // zfail=true  -> closed volume (side walls + light cap + dark cap), the
    //                only variant that stays correct when the camera is
    //                inside the volume, but its light cap is coplanar with
    //                the caster's own surface.
    // zfail=false -> side walls only (z-pass). No caps means nothing is
    //                coplanar with the caster, so the caster can't be
    //                mis-flagged as shadowing itself - but the count is wrong
    //                if the near plane cuts into the volume.
    // Irrlicht keeps both for the same reason (CShadowVolumeSceneNode's
    // UseZFailMethod); pick per-frame based on whether the camera is inside.
    int buildVolumeGPU(const Vec3& lightModelSpace,
                       std::vector<Vec4>& outVerts,
                       bool zfail = true);

private:
    struct Edge
    {
        int   v0, v1;     // vertex indices; edge traverses v0→v1 in tri0 (CCW)
        Vec3  n0;         // face normal of tri0
        Vec3  n1;         // face normal of tri1 (zero if degenerate)
        bool  degenerate; // true = open boundary, always silhouette
    };
    struct Tri { int i0, i1, i2; };  // triangle vertex indices

    std::vector<Vec3> mPositions; // model-space vertex positions
    std::vector<Edge> mEdges;
    std::vector<Tri>  mTris;      // all triangles (for cap generation)
    std::vector<Vec3> mTriNormals;
};

} // namespace Aurora
