#include "Aurora/Scene/MeshManager.h"
#include "Loaders/OgreMeshReader.h"
#include "Primitives/MeshPrimitives.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Log.h"
#include <cctype>

namespace Aurora
{
namespace Scene
{

Mesh* MeshManager::createManual(const std::string& name)
{
    Mesh* m = new Mesh(name);
    mMeshes[name] = m;
    return m;
}

Mesh* MeshManager::getByName(const std::string& name) const
{
    auto it = mMeshes.find(name);
    return (it != mMeshes.end()) ? it->second : nullptr;
}

void MeshManager::remove(const std::string& name)
{
    auto it = mMeshes.find(name);
    if (it != mMeshes.end())
    {
        it->second->release();
        delete it->second;
        mMeshes.erase(it);
    }
}

void MeshManager::removeAll()
{
    for (auto& kv : mMeshes)
    {
        kv.second->release();
        delete kv.second;
    }
    mMeshes.clear();
}

MeshManager::~MeshManager()
{
    removeAll();
}

Mesh* MeshManager::load(const std::string& name, const std::string& filename)
{
    size_t dot = filename.find_last_of('.');
    std::string ext = dot == std::string::npos ? "" : filename.substr(dot + 1);
    for (char& c : ext) c = (char)std::tolower((unsigned char)c);

    if (ext != "mesh")
    {
        Log::error("MeshManager: no loader registered for extension '.%s' (file '%s')", ext.c_str(), filename.c_str());
        return nullptr;
    }

    Mesh* mesh = createManual(name);
    if (!loadOgreMesh(filename, mesh))
    {
        remove(name);
        return nullptr;
    }
    return mesh;
}

bool MeshManager::loadOgreMesh(const std::string& filename, Mesh* outMesh)
{
    ByteArray data = FileSystem::getSingleton().readBinary(filename);
    if (data.size() == 0)
    {
        Log::error("MeshManager: cannot read '%s'", filename.c_str());
        return false;
    }

    return ReadOgreMesh(filename, data, outMesh);
}

Mesh* MeshManager::createBox(const std::string& name, float sx, float sy, float sz)
{
    Mesh* mesh = createManual(name);
    primitives::cube(*mesh, sx, sy, sz);
    return mesh;
}

Mesh* MeshManager::createPlane(const std::string& name, float width, float depth, float uvTiles, int segX, int segZ)
{
    Mesh* mesh = createManual(name);
    primitives::plane(*mesh, width, depth, uvTiles, segX, segZ);
    return mesh;
}

Mesh* MeshManager::createHillsPlane(const std::string& name, float width, float depth, int segX, int segZ,
                                     float (*heightFn)(float x, float z), float uvTiles)
{
    Mesh* mesh = createManual(name);
    primitives::hills_plane(*mesh, width, depth, segX, segZ, heightFn, uvTiles);
    return mesh;
}

Mesh* MeshManager::createHeightfield(const std::string& name, const float* heights, int w, int h, float cellSize, float uvTiles)
{
    Mesh* mesh = createManual(name);
    primitives::heightfield(*mesh, heights, w, h, cellSize, uvTiles);
    return mesh;
}

Mesh* MeshManager::createSphere(const std::string& name, float radius, int rings, int slices)
{
    Mesh* mesh = createManual(name);
    primitives::sphere(*mesh, radius, rings, slices);
    return mesh;
}

Mesh* MeshManager::createCylinder(const std::string& name, float radius, float height, int slices)
{
    Mesh* mesh = createManual(name);
    primitives::cylinder(*mesh, radius, height, slices);
    return mesh;
}

Mesh* MeshManager::createCone(const std::string& name, float radius, float height, int slices)
{
    Mesh* mesh = createManual(name);
    primitives::cone(*mesh, radius, height, slices);
    return mesh;
}

Mesh* MeshManager::createCapsule(const std::string& name, float radius, float height, int rings, int slices)
{
    Mesh* mesh = createManual(name);
    primitives::capsule(*mesh, radius, height, rings, slices);
    return mesh;
}

Mesh* MeshManager::createTorus(const std::string& name, float majorRadius, float minorRadius, int majorSegments, int minorSegments)
{
    Mesh* mesh = createManual(name);
    primitives::torus(*mesh, majorRadius, minorRadius, majorSegments, minorSegments);
    return mesh;
}

} // namespace Scene
} // namespace Aurora
