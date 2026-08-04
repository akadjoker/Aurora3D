#include "WavefrontObjReader.h"
#include "Aurora/Mesh.h"
#include "Aurora/HardwareBuffer.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Log.h"
#include "Aurora/Scene/MeshManager.h"
#include <cstdint>
#include <cstring>
#include <sstream>
#include <unordered_map>
#include <vector>

namespace Aurora
{
namespace Scene
{

namespace
{
using u32 = uint32_t;

std::string dirOf(const std::string& path)
{
    size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? std::string() : path.substr(0, slash + 1);
}

void stripCR(std::string& line)
{
    if (!line.empty() && line.back() == '\r') line.pop_back();
}

// Same interleaved position+normal+uv layout Scene::primitives uses (see
// MeshPrimitives.cpp's PVertex/finish()) - lets .obj meshes share every
// shader column.mesh/athene.mesh already work with.
struct ObjVertex
{
    float x, y, z;
    float nx, ny, nz;
    float u, v;
};

// A face-corner reference into the .obj's global v/vt/vn arrays, resolved
// to 0-based indices ( -1 = not present, e.g. "f 1//3" has no vt).
struct CornerRef
{
    int p = -1, t = -1, n = -1;
    bool operator==(const CornerRef& o) const { return p == o.p && t == o.t && n == o.n; }
};
struct CornerRefHash
{
    size_t operator()(const CornerRef& c) const
    {
        size_t h = static_cast<size_t>(static_cast<uint32_t>(c.p));
        h = h * 1000003u ^ static_cast<size_t>(static_cast<uint32_t>(c.t));
        h = h * 1000003u ^ static_cast<size_t>(static_cast<uint32_t>(c.n));
        return h;
    }
};

struct FaceGroup
{
    std::string materialName;
    std::vector<CornerRef> corners; // already fan-triangulated, 3 per triangle
};

// Resolves a raw .obj index (1-based, or negative = relative to the count
// parsed so far) to a 0-based index. Returns -1 if the token was absent.
int resolveIndex(const std::string& tok, size_t countSoFar)
{
    if (tok.empty()) return -1;
    long v = std::strtol(tok.c_str(), nullptr, 10);
    if (v == 0) return -1;
    if (v > 0) return static_cast<int>(v - 1);
    return static_cast<int>(static_cast<long>(countSoFar) + v);
}

CornerRef parseCorner(const std::string& tok, size_t nPos, size_t nTex, size_t nNorm)
{
    CornerRef c;
    size_t firstSlash = tok.find('/');
    if (firstSlash == std::string::npos)
    {
        c.p = resolveIndex(tok, nPos);
        return c;
    }
    c.p = resolveIndex(tok.substr(0, firstSlash), nPos);
    size_t secondSlash = tok.find('/', firstSlash + 1);
    if (secondSlash == std::string::npos)
    {
        c.t = resolveIndex(tok.substr(firstSlash + 1), nTex);
        return c;
    }
    std::string texTok = tok.substr(firstSlash + 1, secondSlash - firstSlash - 1);
    c.t = resolveIndex(texTok, nTex);
    c.n = resolveIndex(tok.substr(secondSlash + 1), nNorm);
    return c;
}

// Parses one .mtl file's text into `out` (appended, not cleared - a .obj
// can reference more than one mtllib). Only the handful of keys Aurora has
// any use for right now are kept; everything else (Ns/Ka/Ks/Ni/d/illum/...)
// is read past and discarded, same as razor3d's own ObjLoader does.
void parseMtl(const std::string& text, std::vector<ObjMaterialInfo>& out)
{
    std::istringstream ss(text);
    std::string line;
    ObjMaterialInfo* cur = nullptr;
    while (std::getline(ss, line))
    {
        stripCR(line);
        std::istringstream ls(line);
        std::string key;
        ls >> key;
        if (key == "newmtl")
        {
            std::string name;
            std::getline(ls, name);
            while (!name.empty() && name.front() == ' ') name.erase(name.begin());
            out.push_back(ObjMaterialInfo());
            out.back().name = name;
            cur = &out.back();
        }
        else if (cur && key == "Kd")
        {
            ls >> cur->baseColor.x >> cur->baseColor.y >> cur->baseColor.z;
        }
        else if (cur && key == "map_Kd")
        {
            std::string tex;
            std::getline(ls, tex);
            while (!tex.empty() && tex.front() == ' ') tex.erase(tex.begin());
            cur->diffuseTexture = tex;
        }
        else if (cur && (key == "map_Bump" || key == "bump" || key == "map_Disp"))
        {
            std::string tex;
            std::getline(ls, tex);
            while (!tex.empty() && tex.front() == ' ') tex.erase(tex.begin());
            if (cur->normalTexture.empty()) cur->normalTexture = tex;
        }
    }
}

} // namespace

bool ReadWavefrontObj(const std::string& filename, const std::string& text,
                       Mesh* outMesh, std::vector<ObjMaterialInfo>* outMaterials,
                       bool splitByObject)
{
    const std::string baseDir = dirOf(filename);

    std::vector<Vec3> positions;
    std::vector<Vec3> normals;
    std::vector<Vec2> texcoords;
    std::vector<FaceGroup> groups;
    // Keyed by (object, material) when splitByObject is true, material
    // alone otherwise - see the header comment on splitByObject for what
    // each costs/buys. Sponza's own .obj already breaks the level into
    // ~380 separate "o" objects (one per physical column/curtain/vase/...),
    // but many of them share the same material (e.g. every column uses one
    // of a handful of column materials); grouping by material name only
    // merges every one of those into a single submesh spanning the entire
    // building.
    std::unordered_map<std::string, size_t> groupIndexByKey;

    auto currentGroup = [&](const std::string& objectName, const std::string& materialName) -> FaceGroup&
    {
        std::string key = splitByObject ? (objectName + '\x1f' + materialName) : materialName;
        auto it = groupIndexByKey.find(key);
        if (it != groupIndexByKey.end())
            return groups[it->second];
        groupIndexByKey[key] = groups.size();
        groups.push_back(FaceGroup{materialName, {}});
        return groups.back();
    };

    std::string curMaterial; // "" until the first usemtl
    std::string curObject;   // "" until the first "o" line
    std::vector<ObjMaterialInfo> materials;

    std::istringstream ss(text);
    std::string line;
    while (std::getline(ss, line))
    {
        stripCR(line);
        std::istringstream ls(line);
        std::string key;
        ls >> key;
        if (key == "v")
        {
            Vec3 p; ls >> p.x >> p.y >> p.z;
            positions.push_back(p);
        }
        else if (key == "vn")
        {
            Vec3 n; ls >> n.x >> n.y >> n.z;
            normals.push_back(n);
        }
        else if (key == "vt")
        {
            Vec2 t; ls >> t.x >> t.y;
            texcoords.push_back(t);
        }
        else if (key == "usemtl")
        {
            std::string name;
            ls >> name;
            curMaterial = name;
        }
        else if (key == "o")
        {
            std::string name;
            ls >> name;
            curObject = name;
        }
        else if (key == "mtllib")
        {
            std::string mtlFile;
            ls >> mtlFile;
            std::string resolved = baseDir + mtlFile;
            std::string mtlText = FileSystem::getSingleton().readText(resolved);
            if (mtlText.empty())
                Log::error("WavefrontObjReader: mtllib '%s' referenced by '%s' not found", resolved.c_str(), filename.c_str());
            else
                parseMtl(mtlText, materials);
        }
        else if (key == "f")
        {
            std::vector<std::string> toks;
            std::string tok;
            while (ls >> tok) toks.push_back(tok);
            if (toks.size() < 3) continue;

            std::vector<CornerRef> corners;
            corners.reserve(toks.size());
            for (const std::string& t : toks)
                corners.push_back(parseCorner(t, positions.size(), texcoords.size(), normals.size()));

            FaceGroup& g = currentGroup(curObject, curMaterial);
            // Fan triangulation - matches every other n-gon face in this
            // asset class (quads/pentagons from a modelling tool export,
            // never a concave polygon in practice for this kind of static
            // level geometry).
            for (size_t i = 1; i + 1 < corners.size(); ++i)
            {
                g.corners.push_back(corners[0]);
                g.corners.push_back(corners[i]);
                g.corners.push_back(corners[i + 1]);
            }
        }
        // Everything else (g/s/vp/l/...) intentionally ignored - "g" is a
        // finer subdivision than "o" that this reader doesn't need on top
        // of it, and the rest don't apply to static level geometry.
    }

    if (groups.empty())
    {
        Log::error("WavefrontObjReader: '%s' has no faces", filename.c_str());
        return false;
    }

    for (const FaceGroup& g : groups)
    {
        if (g.corners.empty()) continue;

        std::unordered_map<CornerRef, u32, CornerRefHash> dedup;
        std::vector<ObjVertex> verts;
        std::vector<u32> indices;
        indices.reserve(g.corners.size());
        bool anyNormal = false;

        for (const CornerRef& c : g.corners)
        {
            auto it = dedup.find(c);
            if (it != dedup.end())
            {
                indices.push_back(it->second);
                continue;
            }

            ObjVertex v{};
            if (c.p >= 0 && static_cast<size_t>(c.p) < positions.size())
            {
                v.x = positions[c.p].x; v.y = positions[c.p].y; v.z = positions[c.p].z;
            }
            if (c.n >= 0 && static_cast<size_t>(c.n) < normals.size())
            {
                v.nx = normals[c.n].x; v.ny = normals[c.n].y; v.nz = normals[c.n].z;
                anyNormal = true;
            }
            if (c.t >= 0 && static_cast<size_t>(c.t) < texcoords.size())
            {
                v.u = texcoords[c.t].x;
                // OBJ's V is bottom-up; Aurora's other loaders/shaders
                // (see MeshPrimitives.cpp's PVertex) use top-down like
                // every other asset already in this engine.
                v.v = 1.0f - texcoords[c.t].y;
            }

            u32 newIndex = static_cast<u32>(verts.size());
            verts.push_back(v);
            dedup.emplace(c, newIndex);
            indices.push_back(newIndex);
        }

        SubMesh* sm = outMesh->createSubMesh();
        sm->materialName = g.materialName;

        VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
        decl->addElement(0, 0, VET_FLOAT3, VES_POSITION);
        decl->addElement(0, sizeof(float) * 3, VET_FLOAT3, VES_NORMAL);
        decl->addElement(0, sizeof(float) * 6, VET_FLOAT2, VES_TEXTURE_COORDINATES, 0);
        const size_t vertexSize = sizeof(float) * 8;

        sm->vertexData->vertexCount = verts.size();
        HardwareVertexBuffer* vb = new HardwareVertexBuffer(vertexSize, verts.size(), HBU_STATIC);
        vb->lock();
        std::memcpy(vb->getDataPtr(), verts.data(), verts.size() * vertexSize);
        vb->unlock();
        sm->vertexData->vertexBufferBinding->setBinding(0, vb);

        bool need32 = indices.size() > 0xFFFF || verts.size() > 0xFFFF;
        HardwareIndexBuffer::IndexType idxType = need32 ? HardwareIndexBuffer::IT_32BIT : HardwareIndexBuffer::IT_16BIT;
        HardwareIndexBuffer* ib = new HardwareIndexBuffer(idxType, indices.size(), HBU_STATIC);
        ib->lock();
        if (need32)
        {
            std::memcpy(ib->getDataPtr(), indices.data(), indices.size() * sizeof(u32));
        }
        else
        {
            uint16_t* dst = static_cast<uint16_t*>(ib->getDataPtr());
            for (size_t i = 0; i < indices.size(); ++i) dst[i] = static_cast<uint16_t>(indices[i]);
        }
        ib->unlock();
        sm->indexData->indexCount = indices.size();
        sm->indexData->indexBuffer = ib;

        if (!anyNormal)
            MeshManager::getSingleton().generateNormals(sm);
    }

    outMesh->setMaterials(materials);
    if (outMaterials) *outMaterials = materials;
    return true;
}

} // namespace Scene
} // namespace Aurora
