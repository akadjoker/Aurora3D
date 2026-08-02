#ifndef __Aurora_Scene_Loaders_WavefrontObjReader_H__
#define __Aurora_Scene_Loaders_WavefrontObjReader_H__

#include "Aurora/Scene/MeshManager.h" // ObjMaterialInfo
#include <string>
#include <vector>

namespace Aurora
{

class Mesh;

namespace Scene
{

// Parses a plain-text Wavefront .obj (+ its "mtllib"-referenced .mtl, if
// any) into outMesh: each with position+normal+uv (matching
// Scene::primitives' vertex layout - VES_POSITION/VES_NORMAL/
// VES_TEXTURE_COORDINATES(0), so it works with the same shaders
// column.mesh/athene.mesh already use). Faces with >3 vertices are fan-
// triangulated. Submeshes whose source .obj vertices carried no "vn"
// normals get one generated afterward (area-weighted, via
// MeshManager::generateNormals - same as any other normal-less mesh).
//
// splitByObject controls submesh granularity:
//   true  (default) - one SubMesh per (source "o" object, material) pair,
//           i.e. the same granularity the .obj file itself already has
//           (SubMesh::materialName still set to just the material name).
//           Costs more submeshes/draw calls, but gives each piece a tight
//           bounding box - needed for per-submesh frustum culling
//           (Scene::queueEntry/renderShadowCastersRecursive) to actually
//           reject anything on a level where many small objects share one
//           material (e.g. every column in Sponza).
//   false - one SubMesh per material only, merging every "o" object that
//           shares it into one bigger submesh (fewer, larger draw calls -
//           right choice when the scene's own view never has much to cull
//           anyway, or when minimizing draw-call/material-switch count
//           matters more than culling granularity).
// Pick per load() call, not a global default - which is better depends on
// the scene and the camera's typical vantage, not the file format.
//
// `filename` is used only to resolve mtllib/texture paths relative to the
// .obj's own directory (through FileSystem's search paths) - `text` is the
// already-read file contents. outMaterials is optional; when given, it's
// filled with every material the .mtl declared (whether or not any face in
// this particular .obj actually uses it), for the caller to build real
// Aurora Materials/textures from.
bool ReadWavefrontObj(const std::string& filename, const std::string& text,
                       Mesh* outMesh, std::vector<ObjMaterialInfo>* outMaterials,
                       bool splitByObject = true);

} // namespace Scene
} // namespace Aurora

#endif
