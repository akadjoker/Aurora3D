#pragma once

#include "Aurora/Math.h"
#include <vector>

namespace Aurora
{
    class SubMesh;

    class ShadowEdgeList
    {
    public:
        // Build edge list from SubMesh.
        //
        // Requirements:
        // - VES_POSITION must be float3 at byte offset 0 in vertex buffer slot 0.
        // - Index buffer must be 16-bit.
        //
        // build() accepts open meshes for z-pass, but z-fail requires a closed
        // two-manifold mesh. buildVolumeGPU(..., true) returns 0 otherwise.
        bool build(SubMesh* sm);

        // CPU-extruded z-pass side walls only.
        // No caps: camera/near plane must not intersect the shadow volume.
        int buildVolume(const Vec3& lightModelSpace,
                        float extrudeDistance,
                        std::vector<Vec3>& outVerts);

        // GPU-extruded shadow volume.
        //
        // Output:
        // xyz = model-space vertex position
        // w   = 1.0 -> ordinary position
        // w   = 0.0 -> extruded direction, shader must use:
        //                vec4(position - lightModelSpace, 0.0)
        //
        // zfail = false: silhouette walls only, for z-pass.
        // zfail = true : walls + near cap + far cap, for z-fail.
        //
        // Returns zero when zfail is requested for an open/non-manifold mesh.
        int buildVolumeGPU(const Vec3& lightModelSpace,
                           std::vector<Vec4>& outVerts,
                           bool zfail = true);

        bool isClosed() const { return mClosed; }
        size_t getVertexCount() const { return mPositions.size(); }
        size_t getEdgeCount() const { return mEdges.size(); }
        size_t getTriangleCount() const { return mTris.size(); }

    private:
        struct Edge
        {
            int v0;
            int v1;

            // Indices into mTris / mTriNormals.
            int tri0;
            int tri1; // -1 = boundary edge

            bool boundary;
        };

        struct Tri
        {
            int i0;
            int i1;
            int i2;
        };

        std::vector<Vec3> mPositions;
        std::vector<Edge> mEdges;
        std::vector<Tri>  mTris;
        std::vector<Vec3> mTriNormals;

        bool mClosed = false;
    };
}