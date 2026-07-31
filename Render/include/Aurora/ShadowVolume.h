/** ****************************************************************************
  ShadowEdgeList - builds a silhouette edge list from a SubMesh and generates
  Ogre-style GPU-extruded shadow volume geometry for z-fail stencil shadows.

  The output uses Vec4 vertices: xyz = model-space position, w = 1.0 (keep the
  vertex as-is) or 0.0 (GPU vertex shader extrudes it to infinity).

  The GPU vertex shader (sv.vert) performs:
      vec4 shadowPos = vec4(mix(pos - lightPos, pos, keep), keep);
      gl_Position = uProj * uView * uModel * shadowPos;
  When w=1 this is a normal projected point.  When w=0 it is a homogeneous
  direction that projects to the far plane (infinite extrusion).

  buildVolumeGPU() returns a CLOSED shadow volume suitable for z-fail:
    - Side walls  : silhouette-edge quads   (w=1 near, w=0 far)
    - Light cap   : original lit triangles  (w=1) closes the near end
    - Dark cap    : lit triangles extruded  (w=0, reversed winding) closes the far end
**************************************************************************** */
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

    // Ogre-style: GPU-extruded, closed volume (side walls + light cap + dark cap).
    // Output is Vec4: xyz=pos in model space, w=1.0 keep / w=0.0 extrude.
    // Use with sv.vert which handles the infinite extrusion on the GPU.
    int buildVolumeGPU(const Vec3& lightModelSpace,
                       std::vector<Vec4>& outVerts);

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
