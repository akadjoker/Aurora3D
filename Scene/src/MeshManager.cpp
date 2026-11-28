#include "Aurora/Scene/MeshManager.h"
#include "Loaders/OgreMeshReader.h"
#include "Loaders/WavefrontObjReader.h"
#include "Loaders/MCFReader.h"
#include "Loaders/MCFWriter.h"
#include "Primitives/MeshPrimitives.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Log.h"
#include "Aurora/Scene/MaterialSerializer.h"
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

    // Each SkeletalMesh's mMesh already got released/deleted above (it's
    // registered in mMeshes too, via createManual()) - only the wrapper
    // itself needs freeing here.
    for (auto& kv : mSkeletalMeshes)
        delete kv.second;
    mSkeletalMeshes.clear();
}

namespace
{
std::string dirOf(const std::string& path)
{
    size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? std::string() : path.substr(0, slash + 1);
}

std::string materialLibraryOf(const std::string& meshPath)
{
    const size_t dot = meshPath.find_last_of('.');
    return (dot == std::string::npos ? meshPath : meshPath.substr(0, dot)) + ".materials.json";
}
} // namespace

SkeletalMesh* MeshManager::loadSkeletal(const std::string& name, const std::string& mcfFile)
{
    auto it = mSkeletalMeshes.find(name);
    if (it != mSkeletalMeshes.end())
        return it->second;

    ByteArray meshData = FileSystem::getSingleton().readBinary(mcfFile);
    if (meshData.size() == 0)
    {
        Log::error("MeshManager: could not read '%s'", mcfFile.c_str());
        return nullptr;
    }

    Mesh* mesh = createManual(name);
    std::string skeletonLink;
    SkeletalMesh* skel = new SkeletalMesh();
    skel->mName = name;
    if (!ReadMCFMesh(mcfFile, meshData, mesh, &skel->mMaterials, &skeletonLink))
    {
        Log::error("MeshManager: failed to parse '%s'", mcfFile.c_str());
        remove(name);
        delete skel;
        return nullptr;
    }
    skel->mMesh = mesh;

    // Same reason as in load(): without tangents a normal map is silently
    // ignored. A skinned mesh goes through this path, not load(), so it needs
    // its own call - Sinbad's MCF carries no tangent stream.
    generateTangents(mesh);

    if (!skeletonLink.empty())
    {
        std::string skelFile = dirOf(mcfFile) + skeletonLink;
        ByteArray skelData = FileSystem::getSingleton().readBinary(skelFile);
        if (skelData.size() == 0 || !ReadMCFSkeleton(skelFile, skelData, &skel->mSkeleton))
            Log::error("MeshManager: '%s' links skeleton '%s' but it failed to load", mcfFile.c_str(), skelFile.c_str());
    }

    // Same companion-material convention as load(): a skeletal mesh is still
    // a mesh with named material slots, and callers shouldn't have to bind
    // them by hand just because it happens to have bones. Without this a
    // skinned mesh could only ever get materials from demo code matching slot
    // names itself, which is exactly what the old SandboxDemo had to do.
    const std::string materialPath = materialLibraryOf(mcfFile);
    if (FileSystem::getSingleton().exists(materialPath))
    {
        std::map<std::string, Material*> bindings;
        if (!MaterialSerializer::loadMeshLibrary(materialPath, bindings))
            Log::error("MeshManager: failed to load material library '%s'", materialPath.c_str());
        else
            for (const auto& binding : bindings)
                mesh->setMaterial(binding.first, binding.second);
    }

    mSkeletalMeshes[name] = skel;
    return skel;
}

bool MeshManager::loadSkeletalClip(SkeletalMesh* skel, const std::string& mcaFile)
{
    if (!skel) return false;

    ByteArray data = FileSystem::getSingleton().readBinary(mcaFile);
    if (data.size() == 0)
    {
        Log::error("MeshManager: could not read '%s'", mcaFile.c_str());
        return false;
    }

    AnimationClip* clip = new AnimationClip();
    if (!ReadMCFAnimation(mcaFile, data, clip, skel->mSkeleton))
    {
        Log::error("MeshManager: failed to parse clip '%s'", mcaFile.c_str());
        delete clip;
        return false;
    }
    skel->mClips.push_back(clip);
    return true;
}

SkeletalMesh* MeshManager::getSkeletalByName(const std::string& name) const
{
    auto it = mSkeletalMeshes.find(name);
    return (it != mSkeletalMeshes.end()) ? it->second : nullptr;
}

MeshManager::~MeshManager()
{
    removeAll();
}

Mesh* MeshManager::load(const std::string& name, const std::string& filename)
{
    return load(name, filename, nullptr);
}

Mesh* MeshManager::load(const std::string& name, const std::string& filename, std::vector<ObjMaterialInfo>* outObjMaterials,
                         bool objSplitByObject)
{
    size_t dot = filename.find_last_of('.');
    std::string ext = dot == std::string::npos ? "" : filename.substr(dot + 1);
    for (char& c : ext) c = (char)std::tolower((unsigned char)c);

    Mesh* mesh = createManual(name);
    bool ok = false;
    if (ext == "mesh")
        ok = loadOgreMesh(filename, mesh);
    else if (ext == "obj")
        ok = loadWavefrontObj(filename, mesh, outObjMaterials, objSplitByObject);
    else if (ext == "mcf")
        ok = loadMCF(filename, mesh);
    else
        Log::error("MeshManager: no loader registered for extension '.%s' (file '%s')", ext.c_str(), filename.c_str());

    if (!ok)
    {
        remove(name);
        return nullptr;
    }

    // Tangents are derived data, and a normal map is silently ignored without
    // them (the shader checks the tangent's length and falls back to the
    // geometric normal). Generating them here rather than per-format means a
    // material can ask for a normal map regardless of where the mesh came
    // from; it's a no-op when the file already carried tangents, and it adds
    // a separate stream so nothing already in the buffers is disturbed.
    generateTangents(mesh);

    // Sibling "<file>.materials.json" (Aurora::Scene::MaterialSerializer),
    // applied uniformly regardless of mesh format (.mesh/.obj/.mcf) - a
    // material library binds by the mesh's own real submesh material slot
    // names (see loadOgreMesh/loadWavefrontObj/loadMCF setting
    // SubMesh::materialName), and MeshRenderer::setMesh() picks these up
    // automatically. Callers shouldn't have to know or care which loader a
    // mesh went through to get real materials.
    const std::string materialPath = materialLibraryOf(filename);
    if (FileSystem::getSingleton().exists(materialPath))
    {
        std::map<std::string, Material*> bindings;
        if (!MaterialSerializer::loadMeshLibrary(materialPath, bindings))
        {
            Log::error("MeshManager: failed to load material library '%s'", materialPath.c_str());
            remove(name);
            return nullptr;
        }
        for (const auto& binding : bindings)
            mesh->setMaterial(binding.first, binding.second);
    }
    return mesh;
}

bool MeshManager::save(const Mesh* mesh, const std::string& filename)
{
    if (!mesh || mesh->getMaterialBindings().empty())
    {
        Log::error("MeshManager: mesh has no attached materials to save with '%s'", filename.c_str());
        return false;
    }
    const std::string materialPath = materialLibraryOf(filename);
    if (!MaterialSerializer::saveLibrary(mesh->getMaterialBindings(), materialPath))
        return false;
    return WriteMCFMesh(mesh, filename);
}

bool MeshManager::loadMCF(const std::string& filename, Mesh* outMesh)
{
    ByteArray data = FileSystem::getSingleton().readBinary(filename);
    if (data.empty())
    {
        Log::error("MeshManager: cannot read '%s'", filename.c_str());
        return false;
    }
    std::vector<MCFMaterialInfo> materials;
    std::string skeletonLink;
    if (!ReadMCFMesh(filename, data, outMesh, &materials, &skeletonLink))
        return false;

    // CHUNK_MATS is name-only (v2.00) - these are just slot names to bind
    // against below; real color/texture data comes entirely from the
    // sibling .materials.json via MaterialSerializer::loadLibrary.
    std::vector<MeshMaterialInfo> meshMaterials;
    meshMaterials.reserve(materials.size());
    for (const MCFMaterialInfo& source : materials)
    {
        MeshMaterialInfo material;
        material.name = source.name;
        meshMaterials.push_back(material);
    }
    outMesh->setMaterials(std::move(meshMaterials));
    return true;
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

bool MeshManager::loadWavefrontObj(const std::string& filename, Mesh* outMesh, std::vector<ObjMaterialInfo>* outMaterials, bool splitByObject)
{
    std::string text = FileSystem::getSingleton().readText(filename);
    if (text.empty())
    {
        Log::error("MeshManager: cannot read '%s'", filename.c_str());
        return false;
    }

    if (!ReadWavefrontObj(filename, text, outMesh, outMaterials, splitByObject))
        return false;

    // OBJ never carries tangents explicitly. generateTangents() now creates
    // the missing float4 stream itself, so every imported mesh with UV0 and
    // normals is immediately ready for normal-mapped PBR materials.
    generateTangents(outMesh);
    return true;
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
