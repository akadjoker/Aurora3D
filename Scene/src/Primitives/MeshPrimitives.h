#ifndef __Aurora_Scene_Primitives_MeshPrimitives_H__
#define __Aurora_Scene_Primitives_MeshPrimitives_H__

namespace Aurora
{

class Mesh;

namespace Scene
{
namespace primitives
{

// Procedural primitives: fill `out` with one SubMesh (position/normal/uv +
// indices), CPU-side data uploaded immediately - normal use is through
// MeshManager::createBox/createPlane/createSphere, which also own the Mesh.

// axis-aligned box centered at the origin
void cube(Mesh& out, float sizeX, float sizeY, float sizeZ);

// XZ plane at y=0, `uvTiles` repeats of the uv over the whole plane.
// segX/segZ subdivide it - needed if you'll displace it per-vertex
// afterward or want per-quad lighting detail.
void plane(Mesh& out, float width, float depth, float uvTiles = 1.0f, int segX = 1, int segZ = 1);

// same plane, displaced per-vertex by heightFn(worldX, worldZ) with
// recomputed normals - a quick "hills" ground without a full terrain system
void hills_plane(Mesh& out, float width, float depth, int segX, int segZ,
                  float (*heightFn)(float x, float z), float uvTiles = 1.0f);

// brute-force single-mesh terrain from a heightmap: heights[z*w+i] in world
// units, cellSize = world units between samples - no LOD/paging, for small
// patches, props, or previews
void heightfield(Mesh& out, const float* heights, int w, int h, float cellSize, float uvTiles = 1.0f);

// uv sphere centered at the origin
void sphere(Mesh& out, float radius, int rings = 16, int slices = 24);

// Y-axis cylinder, base at y=0, capped
void cylinder(Mesh& out, float radius, float height, int slices = 24);

// Y-axis cone, base at y=0, apex at y=height, capped
void cone(Mesh& out, float radius, float height, int slices = 24);

// Y-axis capsule: a cylindrical body of `height` (center to center of the
// two hemisphere caps) capped by hemispheres of `radius` - total height is
// height + 2*radius, base at y=0
void capsule(Mesh& out, float radius, float height, int rings = 8, int slices = 24);

// torus centered at the origin, ring in the XY plane, hole facing along Z.
// majorRadius = center of the tube to the ring's center; minorRadius = tube
// thickness.
void torus(Mesh& out, float majorRadius, float minorRadius, int majorSegments = 24, int minorSegments = 12);

} // namespace primitives
} // namespace Scene
} // namespace Aurora

#endif
