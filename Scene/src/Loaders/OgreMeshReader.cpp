#include "OgreMeshReader.h"
#include "Aurora/Mesh.h"
#include "Aurora/HardwareBuffer.h"
#include "Aurora/Log.h"
#include <cstring>
#include <map>
#include <vector>

namespace Aurora
{
namespace Scene
{

namespace
{
using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;

// chunk ids (OgreMain/include/OgreMeshFileFormat.h)
constexpr u16 M_HEADER = 0x1000;
constexpr u16 M_MESH = 0x3000;
constexpr u16 M_SUBMESH = 0x4000;
constexpr u16 M_GEOMETRY = 0x5000;
constexpr u16 M_GEOMETRY_VERTEX_DECLARATION = 0x5100;
constexpr u16 M_GEOMETRY_VERTEX_ELEMENT = 0x5110;
constexpr u16 M_GEOMETRY_VERTEX_BUFFER = 0x5200;
constexpr u16 M_GEOMETRY_VERTEX_BUFFER_DATA = 0x5210;

// vertex element semantics (Ogre's VertexElementSemantic)
constexpr u16 OGRE_VES_POSITION = 1;
constexpr u16 OGRE_VES_NORMAL = 4;
constexpr u16 OGRE_VES_DIFFUSE = 5;
constexpr u16 OGRE_VES_TEXTURE_COORDINATES = 7;
constexpr u16 OGRE_VES_TANGENT = 9;

// vertex element types (Ogre's VertexElementType)
constexpr u16 OGRE_VET_FLOAT1 = 0;
constexpr u16 OGRE_VET_FLOAT2 = 1;
constexpr u16 OGRE_VET_FLOAT3 = 2;
constexpr u16 OGRE_VET_FLOAT4 = 3;
constexpr u16 OGRE_VET_COLOUR = 4;
constexpr u16 OGRE_VET_COLOUR_ARGB = 10;
constexpr u16 OGRE_VET_COLOUR_ABGR = 11;

// Matches VertexDeclaration::getAttribLocation's TEXCOORD range (3..7).
constexpr int MAX_UV_SETS = 5;

struct OgreVertex
{
    float x = 0, y = 0, z = 0;
    float nx = 0, ny = 0, nz = 0;
    // Every UV set the mesh declares, not just the first. Ogre's
    // "tex_coord_set 1" (a lightmap's own unwrap, independent of the tiling
    // UV0 the base texture uses) is what RomanBath's materials rely on - see
    // assets/models/fresnel/RomanBath.material.
    float uv[MAX_UV_SETS][2] = {};
    float tx = 0, ty = 0, tz = 0, tw = 1.0f;
    u8 color[4] = {255, 255, 255, 255};
};

// What a given geometry chunk actually carries. Everything the mesh declares
// and our VertexDeclaration can express is kept - dropping attributes that
// exist in the asset just to keep the loader small costs data we can't get
// back later.
struct GeometryLayout
{
    bool hasNormal = false;
    bool hasTangent = false;
    bool hasColor = false;
    bool uvPresent[MAX_UV_SETS] = {};

    int uvSetCount() const
    {
        int n = 0;
        for (int i = 0; i < MAX_UV_SETS; ++i)
            if (uvPresent[i]) n = i + 1;
        return n;
    }
};

struct ChunkHeader { u16 id; u32 length; }; // length includes this 6-byte header

ChunkHeader ReadChunkHeader(ByteArray& r)
{
    ChunkHeader h;
    h.id = r.readU16();
    h.length = r.readU32();
    return h;
}

struct VertexElementDecl { u16 source, type, semantic, offset, index; };
struct VertexBufferBind { u16 vertexSize; std::vector<u8> data; };

// M_GEOMETRY: vertex count, a declaration (one element per attribute) and
// one or more raw interleaved vertex buffers, one per declared "source"
// (bind index). Extracts every attribute the declaration carries that our
// VertexDeclaration can express: POSITION/NORMAL/TANGENT/DIFFUSE and all
// TEXCOORD sets, reporting what was found in `outLayout`.
bool ReadGeometry(ByteArray& r, size_t endPos, std::vector<OgreVertex>& outVerts,
                   GeometryLayout& outLayout)
{
    u32 vertexCount = r.readU32();

    std::vector<VertexElementDecl> decl;
    std::map<u16, VertexBufferBind> buffers;

    while (r.tell() < endPos)
    {
        ChunkHeader ch = ReadChunkHeader(r);
        size_t childEnd = r.tell() + ch.length - 6;

        if (ch.id == M_GEOMETRY_VERTEX_DECLARATION)
        {
            while (r.tell() < childEnd)
            {
                ReadChunkHeader(r); // M_GEOMETRY_VERTEX_ELEMENT, fixed 10-byte payload
                VertexElementDecl e;
                e.source = r.readU16();
                e.type = r.readU16();
                e.semantic = r.readU16();
                e.offset = r.readU16();
                e.index = r.readU16();
                decl.push_back(e);
            }
        }
        else if (ch.id == M_GEOMETRY_VERTEX_BUFFER)
        {
            u16 bindIndex = r.readU16();
            u16 vertexSize = r.readU16();
            ChunkHeader dataHeader = ReadChunkHeader(r); // M_GEOMETRY_VERTEX_BUFFER_DATA
            size_t dataLen = dataHeader.length - 6;
            VertexBufferBind bind;
            bind.vertexSize = vertexSize;
            bind.data.resize(dataLen);
            r.readBytes(bind.data.data(), dataLen);
            buffers[bindIndex] = std::move(bind);
        }
        else
        {
            r.seek(childEnd); // unrecognized at this level - skip
        }
    }

    const VertexElementDecl *posEl = nullptr, *normEl = nullptr, *tanEl = nullptr, *colEl = nullptr;
    const VertexElementDecl *uvEl[MAX_UV_SETS] = {};
    for (const VertexElementDecl& e : decl)
    {
        if (e.semantic == OGRE_VES_POSITION) posEl = &e;
        else if (e.semantic == OGRE_VES_NORMAL) normEl = &e;
        else if (e.semantic == OGRE_VES_TANGENT) tanEl = &e;
        else if (e.semantic == OGRE_VES_DIFFUSE) colEl = &e;
        else if (e.semantic == OGRE_VES_TEXTURE_COORDINATES && e.index < MAX_UV_SETS) uvEl[e.index] = &e;
    }
    if (!posEl) { Log::error("OgreMeshReader: geometry has no POSITION element"); return false; }
    if (posEl->type != OGRE_VET_FLOAT3)
    { Log::error("OgreMeshReader: POSITION element is not FLOAT3 (type=%d) - unsupported", posEl->type); return false; }
    if (normEl && normEl->type != OGRE_VET_FLOAT3)
    { Log::error("OgreMeshReader: NORMAL element is not FLOAT3 (type=%d) - unsupported", normEl->type); return false; }

    // Optional attributes in an unexpected type are dropped, not fatal: the
    // mesh still renders without a tangent/colour/extra UV set, and refusing
    // the whole asset over one attribute would be worse.
    if (tanEl && tanEl->type != OGRE_VET_FLOAT3 && tanEl->type != OGRE_VET_FLOAT4)
    {
        Log::info("OgreMeshReader: TANGENT is type=%d (not FLOAT3/FLOAT4) - ignoring it", tanEl->type);
        tanEl = nullptr;
    }
    if (colEl && colEl->type != OGRE_VET_COLOUR && colEl->type != OGRE_VET_COLOUR_ARGB &&
        colEl->type != OGRE_VET_COLOUR_ABGR)
    {
        Log::info("OgreMeshReader: DIFFUSE is type=%d (not a packed colour) - ignoring it", colEl->type);
        colEl = nullptr;
    }
    for (int s = 0; s < MAX_UV_SETS; ++s)
    {
        if (uvEl[s] && uvEl[s]->type != OGRE_VET_FLOAT2)
        {
            Log::info("OgreMeshReader: TEXCOORD%d is type=%d (not FLOAT2) - ignoring that UV set", s, uvEl[s]->type);
            uvEl[s] = nullptr;
        }
    }

    auto findBuffer = [&](const VertexElementDecl* e) -> const VertexBufferBind* {
        if (!e) return nullptr;
        auto it = buffers.find(e->source);
        return it == buffers.end() ? nullptr : &it->second;
    };
    const VertexBufferBind* posBuf = findBuffer(posEl);
    if (!posBuf) { Log::error("OgreMeshReader: no vertex buffer bound for POSITION's source"); return false; }
    const VertexBufferBind* normBuf = findBuffer(normEl);
    const VertexBufferBind* tanBuf = findBuffer(tanEl);
    const VertexBufferBind* colBuf = findBuffer(colEl);
    const VertexBufferBind* uvBuf[MAX_UV_SETS] = {};
    for (int s = 0; s < MAX_UV_SETS; ++s)
        uvBuf[s] = findBuffer(uvEl[s]);

    outLayout = GeometryLayout();
    outLayout.hasNormal = normBuf != nullptr;
    outLayout.hasTangent = tanBuf != nullptr;
    outLayout.hasColor = colBuf != nullptr;
    for (int s = 0; s < MAX_UV_SETS; ++s)
        outLayout.uvPresent[s] = uvBuf[s] != nullptr;

    outVerts.resize(vertexCount);
    for (u32 i = 0; i < vertexCount; ++i)
    {
        OgreVertex v;
        memcpy(&v.x, posBuf->data.data() + (size_t)i * posBuf->vertexSize + posEl->offset, sizeof(float) * 3);
        if (normBuf)
            memcpy(&v.nx, normBuf->data.data() + (size_t)i * normBuf->vertexSize + normEl->offset, sizeof(float) * 3);
        if (tanBuf)
        {
            const size_t n = (tanEl->type == OGRE_VET_FLOAT4) ? 4 : 3;
            memcpy(&v.tx, tanBuf->data.data() + (size_t)i * tanBuf->vertexSize + tanEl->offset, sizeof(float) * n);
        }
        if (colBuf)
        {
            u32 packed = 0;
            memcpy(&packed, colBuf->data.data() + (size_t)i * colBuf->vertexSize + colEl->offset, sizeof(u32));
            // ARGB/ABGR differ only in whether R or B sits in the low byte;
            // VET_COLOUR is whatever the exporting renderer used, and ABGR
            // (RGBA in memory order on little-endian) is the GL convention.
            if (colEl->type == OGRE_VET_COLOUR_ARGB)
            {
                v.color[0] = (u8)((packed >> 16) & 0xFF);
                v.color[1] = (u8)((packed >> 8) & 0xFF);
                v.color[2] = (u8)(packed & 0xFF);
                v.color[3] = (u8)((packed >> 24) & 0xFF);
            }
            else
            {
                v.color[0] = (u8)(packed & 0xFF);
                v.color[1] = (u8)((packed >> 8) & 0xFF);
                v.color[2] = (u8)((packed >> 16) & 0xFF);
                v.color[3] = (u8)((packed >> 24) & 0xFF);
            }
        }
        for (int s = 0; s < MAX_UV_SETS; ++s)
            if (uvBuf[s])
                memcpy(v.uv[s], uvBuf[s]->data.data() + (size_t)i * uvBuf[s]->vertexSize + uvEl[s]->offset,
                       sizeof(float) * 2);
        outVerts[i] = v;
    }
    return true;
}

// Builds a real Aurora SubMesh from parsed vertices/indices/material name.
void FillSubMesh(SubMesh* sm, const std::vector<OgreVertex>& verts, const GeometryLayout& layout,
                  const std::vector<u32>& indices, const std::string& materialName)
{
    sm->materialName = materialName;

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    size_t offset = 0;
    decl->addElement(0, offset, VET_FLOAT3, VES_POSITION); offset += sizeof(float) * 3;
    size_t normalOffset = offset;
    if (layout.hasNormal) { decl->addElement(0, offset, VET_FLOAT3, VES_NORMAL); offset += sizeof(float) * 3; }
    size_t tangentOffset = offset;
    if (layout.hasTangent) { decl->addElement(0, offset, VET_FLOAT4, VES_TANGENT); offset += sizeof(float) * 4; }
    size_t colorOffset = offset;
    if (layout.hasColor) { decl->addElement(0, offset, VET_UBYTE4, VES_COLOR); offset += 4; }
    size_t uvOffset[MAX_UV_SETS] = {};
    for (int s = 0; s < MAX_UV_SETS; ++s)
    {
        uvOffset[s] = offset;
        if (layout.uvPresent[s])
        {
            decl->addElement(0, offset, VET_FLOAT2, VES_TEXTURE_COORDINATES, (unsigned short)s);
            offset += sizeof(float) * 2;
        }
    }
    size_t vertexSize = offset;

    sm->vertexData->vertexCount = verts.size();
    HardwareVertexBuffer* vb = new HardwareVertexBuffer(vertexSize, verts.size(), HBU_STATIC);
    vb->lock();
    u8* dst = static_cast<u8*>(vb->getDataPtr());
    for (size_t i = 0; i < verts.size(); ++i)
    {
        u8* row = dst + i * vertexSize;
        memcpy(row, &verts[i].x, sizeof(float) * 3);
        if (layout.hasNormal) memcpy(row + normalOffset, &verts[i].nx, sizeof(float) * 3);
        if (layout.hasTangent) memcpy(row + tangentOffset, &verts[i].tx, sizeof(float) * 4);
        if (layout.hasColor) memcpy(row + colorOffset, verts[i].color, 4);
        for (int s = 0; s < MAX_UV_SETS; ++s)
            if (layout.uvPresent[s])
                memcpy(row + uvOffset[s], verts[i].uv[s], sizeof(float) * 2);
    }
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    bool need32 = indices.size() > 0xFFFF;
    HardwareIndexBuffer::IndexType idxType = need32 ? HardwareIndexBuffer::IT_32BIT : HardwareIndexBuffer::IT_16BIT;
    HardwareIndexBuffer* ib = new HardwareIndexBuffer(idxType, indices.size(), HBU_STATIC);
    ib->lock();
    if (need32)
    {
        memcpy(ib->getDataPtr(), indices.data(), indices.size() * sizeof(u32));
    }
    else
    {
        uint16_t* dst16 = static_cast<uint16_t*>(ib->getDataPtr());
        for (size_t i = 0; i < indices.size(); ++i) dst16[i] = (uint16_t)indices[i];
    }
    ib->unlock();
    sm->indexData->indexCount = indices.size();
    sm->indexData->indexBuffer = ib;
}

// M_SUBMESH: material name, index buffer, then either a reference to the
// mesh's shared geometry or its own dedicated M_GEOMETRY. Trailing optional
// chunks (operation type, bone assignments, texture aliases) are skipped in
// bulk via the chunk's own declared end.
bool ReadSubMesh(ByteArray& r, size_t endPos, Mesh* mesh,
                  const std::vector<OgreVertex>* sharedVerts, const GeometryLayout& sharedLayout)
{
    std::string materialName = r.readString();
    bool useSharedVertices = r.readBool();
    u32 indexCount = r.readU32();
    bool indexes32Bit = r.readBool();

    std::vector<u32> indices(indexCount);
    for (u32 i = 0; i < indexCount; ++i)
        indices[i] = indexes32Bit ? r.readU32() : (u32)r.readU16();

    std::vector<OgreVertex> ownVerts;
    const std::vector<OgreVertex>* verts = nullptr;
    GeometryLayout layout;

    if (useSharedVertices)
    {
        if (!sharedVerts)
        {
            Log::error("OgreMeshReader: submesh '%s' uses shared vertices but the mesh declared none", materialName.c_str());
            return false;
        }
        verts = sharedVerts;
        layout = sharedLayout;
    }
    else
    {
        if (r.tell() >= endPos)
        {
            Log::error("OgreMeshReader: submesh '%s' has no dedicated geometry", materialName.c_str());
            return false;
        }
        ChunkHeader geomHeader = ReadChunkHeader(r);
        if (geomHeader.id != M_GEOMETRY)
        {
            Log::error("OgreMeshReader: expected M_GEOMETRY in submesh '%s', got chunk 0x%x", materialName.c_str(), geomHeader.id);
            return false;
        }
        size_t geomEnd = r.tell() + geomHeader.length - 6;
        if (!ReadGeometry(r, geomEnd, ownVerts, layout)) return false;
        verts = &ownVerts;
    }

    r.seek(endPos); // skip whatever optional trailing chunks remain

    SubMesh* sm = mesh->createSubMesh();
    FillSubMesh(sm, *verts, layout, indices, materialName);

    Log::info("OgreMeshReader: submesh '%s': %zu verts, %zu tris", materialName.c_str(), verts->size(), indices.size() / 3);
    return true;
}

} // namespace

bool ReadOgreMesh(const std::string& filename, ByteArray& r, Mesh* outMesh)
{
    // M_HEADER: bare u16 id + '\n'-terminated version string, no length field
    u16 headerId = r.readU16();
    if (headerId != M_HEADER) { Log::error("OgreMeshReader: not an Ogre .mesh file (bad header id)"); return false; }
    std::string version = r.readString();
    if (version != "[MeshSerializer_v1.100]")
    {
        Log::error("OgreMeshReader: unsupported version '%s' - only MeshSerializer_v1.100 (Ogre >= 1.10) is supported", version.c_str());
        return false;
    }

    ChunkHeader meshHeader = ReadChunkHeader(r);
    if (meshHeader.id != M_MESH) { Log::error("OgreMeshReader: expected M_MESH chunk"); return false; }
    size_t meshEnd = r.tell() + meshHeader.length - 6;

    bool skeletallyAnimated = r.readBool();
    if (skeletallyAnimated)
        Log::info("OgreMeshReader: '%s' is marked skeletally animated - skeleton/bone data will be ignored (static-only loader)", filename.c_str());

    std::vector<OgreVertex> sharedVertices;
    bool hasShared = false;
    GeometryLayout sharedLayout;

    while (r.tell() < meshEnd)
    {
        ChunkHeader ch = ReadChunkHeader(r);
        size_t childEnd = r.tell() + ch.length - 6;

        if (ch.id == M_GEOMETRY)
        {
            if (!ReadGeometry(r, childEnd, sharedVertices, sharedLayout)) return false;
            hasShared = true;
        }
        else if (ch.id == M_SUBMESH)
        {
            if (!ReadSubMesh(r, childEnd, outMesh, hasShared ? &sharedVertices : nullptr, sharedLayout))
                return false;
        }
        else
        {
            // skeleton link, bone assignments, LOD levels, bounds, name
            // table, edge lists, poses, animations - all out of scope for a
            // static mesh loader
            r.seek(childEnd);
        }
    }

    if (outMesh->getSubMeshes().empty())
    {
        Log::error("OgreMeshReader: no submeshes found in '%s'", filename.c_str());
        return false;
    }
    return true;
}

} // namespace Scene
} // namespace Aurora
