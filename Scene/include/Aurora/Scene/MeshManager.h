#ifndef __Aurora_Scene_MeshManager_H__
#define __Aurora_Scene_MeshManager_H__

#include "Aurora/Mesh.h"
#include "Aurora/Scene/SkeletalMesh.h"
#include <map>
#include <string>

namespace Aurora
{
namespace Scene
{

// One material parsed out of a .obj's companion .mtl file (see
// Loaders/WavefrontObjReader) - only the fields Aurora has a shading path
// for today (diffuse + normal map). Public here (rather than buried in the
// obj loader's own header, which lives under src/) so callers of
// MeshManager::load()'s 3-arg overload can build real Materials/textures
// from it without reaching into Scene/src.
struct ObjMaterialInfo
{
    std::string name;
    std::string diffuseTexture; // relative to the .obj's own directory, empty if none
    std::string normalTexture;  // relative to the .obj's own directory, empty if none
};

// Owns every Mesh in the engine - creation, file loading and destruction all
// go through here, so there's a single owner for Mesh lifetime and a single
// place that knows how to turn a file into a Mesh. Nothing outside
// MeshManager ever deletes a Mesh*.
class MeshManager
{
public:
    static MeshManager& getSingleton()
    {
        static MeshManager inst;
        return inst;
    }

    ~MeshManager();

    Mesh* createManual(const std::string& name);
    Mesh* getByName(const std::string& name) const;
    void remove(const std::string& name);
    void removeAll();

    // Creates a new Mesh named `name` and fills it from `filename`,
    // dispatching on the file extension (each format's parser lives in its
    // own file under Loaders/, e.g. Loaders/OgreMeshReader). On failure the
    // mesh is removed again and nullptr is returned - never leaves a
    // half-filled Mesh registered.
    Mesh* load(const std::string& name, const std::string& filename);

    // Same as above, plus (for "obj" files only - ignored for every other
    // extension) fills outObjMaterials with every material the .obj's
    // mtllib declared, so the caller can build real Aurora Materials with
    // the right textures wired in. See SubMesh::materialName for how a
    // loaded mesh's submeshes reference these by name.
    //
    // objSplitByObject (obj files only) - see WavefrontObjReader.h's
    // ReadWavefrontObj for what this trades off: true (default) keeps each
    // source "o" object as its own submesh (needed for per-submesh frustum
    // culling to have anything to reject on a level where many small
    // objects share one material); false merges by material alone, fewer/
    // bigger submeshes. Pick per call based on the scene, not blindly.
    Mesh* load(const std::string& name, const std::string& filename, std::vector<ObjMaterialInfo>* outObjMaterials,
               bool objSplitByObject = true);

    // Writes a static mesh to Aurora's binary Mesh Chunk Format. Vertex
    // streams are flattened into a canonical cache layout; submesh material
    // names are preserved and their full render state lives in JSON assets.
    bool save(const Mesh* mesh, const std::string& filename);


    Mesh* createBox(const std::string& name, float sx, float sy, float sz);
    Mesh* createPlane(const std::string& name, float width, float depth, float uvTiles = 1.0f, int segX = 1, int segZ = 1);
    Mesh* createHillsPlane(const std::string& name, float width, float depth, int segX, int segZ,
                            float (*heightFn)(float x, float z), float uvTiles = 1.0f);
    Mesh* createHeightfield(const std::string& name, const float* heights, int w, int h, float cellSize, float uvTiles = 1.0f);
    Mesh* createSphere(const std::string& name, float radius, int rings = 16, int slices = 24);
    Mesh* createCylinder(const std::string& name, float radius, float height, int slices = 24);
    Mesh* createCone(const std::string& name, float radius, float height, int slices = 24);
    Mesh* createCapsule(const std::string& name, float radius, float height, int rings = 8, int slices = 24);
    Mesh* createTorus(const std::string& name, float majorRadius, float minorRadius, int majorSegments = 24, int minorSegments = 12);

 

    // Recomputes VES_NORMAL from triangle geometry (area-weighted vertex
    // normal averaging). Requires the submesh to already have a VES_NORMAL
    // element in its VertexDeclaration. Returns false if it doesn't.
    bool generateNormals(SubMesh* subMesh);
    bool generateNormals(Mesh* mesh);

    // Recomputes VES_TANGENT from positions + UV set 0 + normals (Lengyel's
    // method). If the tangent channel does not exist, creates an owned
    // float4 vertex stream automatically; existing vertex streams are not
    // copied or discarded. Returns false when UV0 or normals are missing.
    bool generateTangents(SubMesh* subMesh);
    bool generateTangents(Mesh* mesh);

    // Bakes a transform permanently into vertex data: position by m, normal/
    // tangent by m's inverse-transpose (correct under non-uniform scale). Use
    // to fix importer axis conventions or to merge static geometry into
    // world space before discarding the scene node.
    bool transform(SubMesh* subMesh, const Mat4& m);
    bool transform(Mesh* mesh, const Mat4& m);

    // Flips a mesh inside-out: negates every normal (and tangent, if
    // present) and reverses each triangle's winding. Use to turn an
    // outward-facing shape (e.g. a box) into one meant to be seen from the
    // inside (skybox, room shell).
    bool invertFaces(SubMesh* subMesh);
    bool invertFaces(Mesh* mesh);

    // Loads an MCF rig (mesh + materials + the skeleton its CHUNK_SKLI link
    // points at, resolved relative to mcfFile's own directory) as one owned
    // SkeletalMesh - same single-owner convention as every other Mesh here,
    // just bundling the skeleton/clips a rig needs alongside its geometry
    // (see SkeletalMesh.h for why: Mesh is Render-level and can't hold a
    // Skeleton* itself, Scene-level MeshManager is where that link lives
    // instead). Returns the existing instance if `name` is already loaded.
    SkeletalMesh* loadSkeletal(const std::string& name, const std::string& mcfFile);

    // Loads one more .mca clip into an already-loaded SkeletalMesh. The
    // clip's AnimationPlayer::play() name comes from the file's own
    // CHUNK_INFO name, not `mcaFile`.
    bool loadSkeletalClip(SkeletalMesh* skel, const std::string& mcaFile);

    SkeletalMesh* getSkeletalByName(const std::string& name) const;

private:
    MeshManager() {}
    bool loadOgreMesh(const std::string& filename, Mesh* outMesh);
    bool loadWavefrontObj(const std::string& filename, Mesh* outMesh, std::vector<ObjMaterialInfo>* outMaterials, bool splitByObject);
    bool loadMCF(const std::string& filename, Mesh* outMesh);

    std::map<std::string, Mesh*> mMeshes;
    std::map<std::string, SkeletalMesh*> mSkeletalMeshes;
};

} // namespace Scene
} // namespace Aurora

#endif
