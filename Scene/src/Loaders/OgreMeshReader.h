#ifndef __Aurora_Scene_Loaders_OgreMeshReader_H__
#define __Aurora_Scene_Loaders_OgreMeshReader_H__

#include "Aurora/ByteArray.h"
#include <string>

namespace Aurora
{

class Mesh;

namespace Scene
{

// Parses an Ogre binary .mesh (MeshSerializer_v1.100) already loaded into
// `data` into `outMesh`. Static geometry only - no skeleton/bone weights/
// animation; those chunks are skipped by their declared length, not
// misread. Returns false and logs an error on any format mismatch.
// Consumes `data`'s read cursor (not const).
bool ReadOgreMesh(const std::string& filename, ByteArray& data, Mesh* outMesh);

} // namespace Scene
} // namespace Aurora

#endif
