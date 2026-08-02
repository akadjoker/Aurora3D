#pragma once
// ── self-contained integer/float typedefs (no engine dependency) ──
#include <cstdint>
#include <cstddef>

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;
using s64 = std::int64_t;
using f32 = float;
using f64 = double;

// ═══════════════════════════════════════════════════════════════════════════
//  MCF — Mesh Chunk Format v1.00  (".mcf" / ".mcs" / ".mca")
//
//  Self-describing, chunk-based, vertex-declaration driven.
//  Inspired by OGRE's mesh/skeleton split + vertex declaration.
//
//  Three separate files:
//    name.mcf  -> geometry + materials (+ optional skeleton LINK + lightmaps)
//    name.mcs  -> skeleton only (bones + bind pose)
//    name_<clip>.mca -> one animation clip per file
//
//  Every value is little-endian by default (see header flags).
//  Strings are NUL-terminated (cstr).
//  Full design notes: MESH_FORMAT.md
// ═══════════════════════════════════════════════════════════════════════════

// ── File magics (u32 = 4 ASCII bytes written little-endian) ──
constexpr u32 MCF_MESH_MAGIC = 0x4D46434D; // "MCFM"  mesh
constexpr u32 MCF_SKEL_MAGIC = 0x5346434D; // "MCFS"  skeleton
constexpr u32 MCF_ANIM_MAGIC = 0x4146434D; // "MCFA"  animation

constexpr u32 MCF_VERSION = 101;           // v1.01

// Header flags
constexpr u32 MCF_FLAG_BIG_ENDIAN = 1 << 0;

// ── Common chunk ids ──
constexpr u32 CHUNK_MATS = 0x4D415453;  // "MATS" materials
constexpr u32 CHUNK_VDCL = 0x4C434456;  // "VDCL" vertex declaration
constexpr u32 CHUNK_VBUF = 0x46554256;  // "VBUF" vertex buffer(s)
constexpr u32 CHUNK_SURF = 0x46525553;  // "SURF" surface (submesh)
constexpr u32 CHUNK_IDXS = 0x53445849;  // "IDXS" indices (nested in SURF)
constexpr u32 CHUNK_SKIN = 0x4E494B53;  // "SKIN" joints/weights (nested in SURF)
constexpr u32 CHUNK_SKLI = 0x494C4B53;  // "SKLI" skeleton link (in MCF)
constexpr u32 CHUNK_LMPK = 0x4B504D4C;  // "LMPK" lightmap pack (in MCF, end)
constexpr u32 CHUNK_BONE = 0x454E4F42;  // "BONE" bones (in MCS)
constexpr u32 CHUNK_INFO = 0x4F464E49;  // "INFO" animation info (in MCA)
constexpr u32 CHUNK_CHAN = 0x4E414843;  // "CHAN" per-bone channel (in MCA)
constexpr u32 CHUNK_KEYS = 0x5359454B;  // "KEYS" keyframes (nested in CHAN)

// ── Vertex element semantics (VDCL.semantic) ──
// UV sets are UNBOUNDED: use MCFS_TEXCOORD + the element's `index` field,
// so index 0..N = uv0..uvN (albedo, detail, lightmap, detail2, ...).
enum MCFSemantic : u8
{
    MCFS_POSITION = 1,
    MCFS_NORMAL   = 2,
    MCFS_TANGENT  = 3,     // Vec4 (xyz + handness), optional
    MCFS_COLOR    = 4,     // optional; `index` = color set (usually 0)
    MCFS_TEXCOORD = 5,     // UV set; `index` = set number 0..N
    MCFS_JOINT_INDEX = 8,  // UBYTE4; `index` = joint set (usually 0)
    MCFS_JOINT_WEIGHT = 9, // FLOAT4; `index` = joint set (usually 0)
};

#define MCF_MAX_UV_SETS 8   // practical cap for tooling; layout allows more

// ── Vertex element types (VDCL.type) ──
enum MCFType : u8
{
    MCFT_FLOAT1 = 1,   // 4 bytes
    MCFT_FLOAT2 = 2,   // 8 bytes
    MCFT_FLOAT3 = 3,   // 12 bytes
    MCFT_FLOAT4 = 4,   // 16 bytes
    MCFT_UBYTE4 = 9,   // 4 bytes (joint indices)
    MCFT_USHORT4 = 10, // 8 bytes
};

// ── Material kinds (MATS.kind) ──
enum MCFMaterialKind : u8
{
    MCFK_BASIC      = 0,
    MCFK_REFLECTIVE = 1,
    MCFK_PBR        = 2,
};

// ── Texture types (per-texture in MATS) ──
enum MCFTextureType : u8
{
    MCFTEX_ALBEDO   = 0,
    MCFTEX_NORMAL   = 1,
    MCFTEX_DETAIL   = 2,
    MCFTEX_LIGHTMAP = 3,
    MCFTEX_EMISSIVE = 4,
};

// ── Surface flags (SURF.flags) ──
constexpr u32 MCFSURF_SKINNED = 1 << 0;
constexpr u32 MCFSURF_TWO_SIDED = 1 << 1;

// ── Lightmap image formats (LMPK.format) ──
enum MCFImageFormat : u8
{
    MCFIMG_RGBA8 = 0,   // 4 bytes/px
    MCFIMG_RGB8  = 1,   // 3 bytes/px
    MCFIMG_DXT1  = 2,
    MCFIMG_DXT5  = 3,
};

// ═══════════════════════════════════════════════════════════════════════════
//  BYTE LAYOUT
// ═══════════════════════════════════════════════════════════════════════════

// ── Header (all three file types) ──────────────────────────────────────────
//   u32 magic          MCF_MESH_MAGIC / MCF_SKEL_MAGIC / MCF_ANIM_MAGIC
//   u32 version        MCF_VERSION
//   u32 headerFlags    MCF_FLAG_*
//
// ── Chunk wrapper ──────────────────────────────────────────────────────────
//   u32 chunkId        one of CHUNK_*
//   u32 chunkLength    payload size in bytes (not counting id+length)
//   u8  payload[...]

// ── MCF (mesh) top-level chunks ────────────────────────────────────────────
//
// CHUNK_MATS:
//   u32 count
//   per material:
//     cstr name
//     u8  kind                      MCFMaterialKind
//     f32 baseColor[3]
//     f32 metallic, roughness, specular, shininess
//     u8  textureCount              only EXISTING textures are stored (no empty)
//     per texture:
//       u8  type                    MCFTextureType (0=albedo,1=normal,2=detail,
//                                                   3=lightmap,4=emissive)
//       u8  uvSet                   which UV SET this texture samples
//       f32 scale                   tiling scale (1.0 = none)
//       cstr path
//
// CHUNK_VDCL:   (declares EXACTLY the elements each vertex has — per mesh)
//   u32 elementCount
//   per element:
//     u8  semantic                 MCFSemantic
//     u8  type                     MCFType
//     u8  buffer                   source vertex buffer index
//     u8  index                    UV/color/joint SET (0,1,2,...N)
//     u16 offset                   byte offset within the interleaved vertex
//
// CHUNK_VBUF:   (raw interleaved vertex data, one per source)
//   u8  bufferIndex
//   u8  pad[3]
//   u32 vertexCount
//   u32 stride                     bytes per vertex
//   u8  data[vertexCount * stride]
//   NOTE: VBUF may appear at mesh level (shared geometry) OR nested inside
//   a CHUNK_SURF (per-surface geometry, like OGRE submeshes). When nested,
//   its bufferIndex is local to that surface.
//
// CHUNK_SURF:   (one per submesh/surface)
//   u32 materialIndex
//   u32 flags                      MCFSURF_*
//   CHUNK_VBUF ...                 (per-surface geometry, if not shared)
//   CHUNK_IDXS:
//     u8  indexSize                (2 = u16, 4 = u32)
//     u8  pad[3]
//     u32 indexCount
//     u8  indices[indexCount * indexSize]
//   CHUNK_SKIN:   (only if MCFSURF_SKINNED)
//     u32 vertexCount
//     per vertex: u8 joint[4], f32 weight[4]
//
// CHUNK_SKLI:   (optional — points to the .mcs file)
//   cstr skeletonFile              e.g. "robot.mcs"
//
// CHUNK_LMPK:   (optional — embedded lightmaps, MUST be last chunk)
//   u32 count
//   per lightmap:
//     cstr name
//     u32 width, height
//     u8  format                   MCFImageFormat
//     u8  pad[3]
//     u32 dataSize
//     u8  data[dataSize]

// ── MCS (skeleton) ─────────────────────────────────────────────────────────
// CHUNK_BONE:
//   u32 count
//   per bone:
//     cstr name
//     s32 parentIndex              (-1 = root)
//     f32 bindLocal[16]            local transform in bind pose (column-major)
//     f32 bindInverse[16]          inverse bind pose (world, column-major)

// ── MCA (animation, one clip per file) ─────────────────────────────────────
// CHUNK_INFO:
//   cstr name
//   f32 duration                   seconds
//   f32 ticksPerSecond             (30 = usual)
//   u32 channelCount
// CHUNK_CHAN:   (one per animated bone)
//   cstr boneName
//   u32 keyCount
//   CHUNK_KEYS:
//     per keyframe:
//       f32 time
//       f32 position[3]
//       f32 rotation[4]            quaternion (x,y,z,w)
//       f32 scale[3]
//
// ═══════════════════════════════════════════════════════════════════════════

// Convenience: bytes for a given vertex element type (for stride computation)
inline u32 MCFTypeSize(MCFType t)
{
    switch (t)
    {
    case MCFT_FLOAT1: return 4;
    case MCFT_FLOAT2: return 8;
    case MCFT_FLOAT3: return 12;
    case MCFT_FLOAT4: return 16;
    case MCFT_UBYTE4: return 4;
    case MCFT_USHORT4: return 8;
    }
    return 0;
}
