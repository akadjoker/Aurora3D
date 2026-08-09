#include "MCFReader.h"
#include "Aurora/Scene/Animation/Skeleton.h"
#include "Aurora/Scene/Animation/AnimationClip.h"
#include "Aurora/Mesh.h"
#include "Aurora/HardwareBuffer.h"
#include "Aurora/Scene/MeshManager.h"
#include "Aurora/Log.h"
#include <cstring>
#include <unordered_map>

namespace Aurora
{
    namespace Scene
    {

        namespace
        {

            constexpr u32 MCF_SKEL_MAGIC = 0x5346434D; // "MCFS"
            constexpr u32 MCF_ANIM_MAGIC = 0x4146434D; // "MCFA"

            constexpr u32 CHUNK_BONE = 0x454E4F42; // "BONE"
            constexpr u32 CHUNK_INFO = 0x4F464E49; // "INFO"
            constexpr u32 CHUNK_CHAN = 0x4E414843; // "CHAN"
            constexpr u32 CHUNK_KEYS = 0x5359454B; // "KEYS"

            constexpr u32 MCF_MESH_MAGIC = 0x4D46434D; // "MCFM"
            constexpr u32 MCF_VERSION = 200;           // v2.00 - see MCFMeshFormat.hpp
            constexpr u32 CHUNK_MATS = 0x4D415453;     // "MATS"
            constexpr u32 CHUNK_VDCL = 0x4C434456;     // "VDCL"
            constexpr u32 CHUNK_VBUF = 0x46554256;     // "VBUF"
            constexpr u32 CHUNK_SURF = 0x46525553;     // "SURF"
            constexpr u32 CHUNK_IDXS = 0x53445849;     // "IDXS"
            constexpr u32 CHUNK_SKIN = 0x4E494B53;     // "SKIN"
            constexpr u32 CHUNK_SKLI = 0x494C4B53;     // "SKLI"

            constexpr u8 MCFS_POSITION = 1;
            constexpr u8 MCFS_NORMAL = 2;
            constexpr u8 MCFS_TANGENT = 3;
            constexpr u8 MCFS_TEXCOORD = 5;

            constexpr u32 MCFSURF_SKINNED = 1u << 0;

            struct VdclElement
            {
                u8 semantic, type, buffer, index;
                u16 offset;
            };

            float readF32(ByteArray &r)
            {
                u32 bits = r.readU32();
                float f;
                std::memcpy(&f, &bits, sizeof(f));
                return f;
            }

            int32_t readS32(ByteArray &r)
            {
                return static_cast<int32_t>(r.readU32());
            }

            std::string readCStr(ByteArray &r)
            {
                std::string s;
                for (;;)
                {
                    char c = r.readChar();
                    if (c == '\0')
                        break;
                    s.push_back(c);
                }
                return s;
            }

            Mat4 readMat4(ByteArray &r)
            {
                // File stores column-major float[16], identical to Aurora's own
                // Mat4::x[16] flat layout (union with c[col][row]) - straight copy,
                // no transposition needed.
                Mat4 m;
                for (int i = 0; i < 16; ++i)
                    m.x[i] = readF32(r);
                return m;
            }

            bool readHeader(const std::string &filename, ByteArray &r, u32 expectedMagic)
            {
                if (!r.canRead(12))
                {
                    Log::error("MCFReader: '%s' too small for a header", filename.c_str());
                    return false;
                }
                u32 magic = r.readU32();
                u32 version = r.readU32();
                u32 flags = r.readU32();
                if (magic != expectedMagic)
                {
                    Log::error("MCFReader: '%s' has wrong magic (0x%08X, expected 0x%08X)",
                               filename.c_str(), magic, expectedMagic);
                    return false;
                }
                if (flags & 1u) // MCF_FLAG_BIG_ENDIAN
                {
                    Log::error("MCFReader: '%s' is big-endian - not supported", filename.c_str());
                    return false;
                }
                if (version != MCF_VERSION)
                {
                    Log::error("MCFReader: '%s' is version %u.%02u, expected %u.%02u - "
                               "v1.01 files embedded material data inline and are no longer "
                               "readable; re-export from source",
                               filename.c_str(), version / 100, version % 100,
                               MCF_VERSION / 100, MCF_VERSION % 100);
                    return false;
                }
                return true;
            }
        } // namespace

        bool ReadMCFSkeleton(const std::string &filename, ByteArray &data, Skeleton *outSkeleton)
        {
            if (!outSkeleton)
                return false;
            if (!readHeader(filename, data, MCF_SKEL_MAGIC))
                return false;

            bool haveBones = false;
            while (data.canRead(8))
            {
                u32 chunkId = data.readU32();
                u32 chunkLength = data.readU32();
                size_t chunkEnd = data.tell() + chunkLength;

                if (chunkId == CHUNK_BONE)
                {
                    u32 count = data.readU32();
                    for (u32 i = 0; i < count; ++i)
                    {
                        std::string name = readCStr(data);
                        int32_t parent = readS32(data);
                        Mat4 bindLocal = readMat4(data);
                        Mat4 bindInverse = readMat4(data);
                        outSkeleton->add_bone(name.c_str(), parent, bindLocal, bindInverse);
                    }
                    haveBones = true;
                }

                // Skip whatever's left of this chunk (unrecognized chunk, or
                // trailing bytes readHeader-agnostic future fields might add) -
                // same defensive pattern OgreMeshReader.cpp uses.
                data.seek(static_cast<long long>(chunkEnd));
            }

            if (!haveBones)
            {
                Log::error("MCFReader: '%s' has no CHUNK_BONE", filename.c_str());
                return false;
            }
            outSkeleton->finalize();
            return true;
        }

        bool ReadMCFAnimation(const std::string &filename, ByteArray &data, AnimationClip *outClip,
                              const Skeleton &skeleton)
        {
            if (!outClip)
                return false;
            if (!readHeader(filename, data, MCF_ANIM_MAGIC))
                return false;

            bool haveInfo = false;
            int droppedChannels = 0;
            while (data.canRead(8))
            {
                u32 chunkId = data.readU32();
                u32 chunkLength = data.readU32();
                size_t chunkEnd = data.tell() + chunkLength;

                if (chunkId == CHUNK_INFO)
                {
                    std::string name = readCStr(data);
                    float duration = readF32(data);
                    /*ticksPerSecond*/ readF32(data);
                    /*channelCount*/ data.readU32();
                    outClip->set_name(name);
                    outClip->set_duration(duration);
                    haveInfo = true;
                }
                else if (chunkId == CHUNK_CHAN)
                {
                    std::string boneName = readCStr(data);
                    u32 keyCount = data.readU32();

                    BoneTrack track;
                    track.bone = skeleton.find_bone(boneName.c_str());
                    if (track.bone < 0)
                    {
                        Log::error("MCFReader: '%s' channel for unknown bone '%s' - dropped",
                                   filename.c_str(), boneName.c_str());
                        ++droppedChannels;
                    }

                    while (data.canRead(8) && data.tell() < chunkEnd)
                    {
                        u32 nestedId = data.readU32();
                        u32 nestedLength = data.readU32();
                        size_t nestedEnd = data.tell() + nestedLength;
                        if (nestedId == CHUNK_KEYS)
                        {
                            track.times.reserve(keyCount);
                            track.positions.reserve(keyCount);
                            track.rotations.reserve(keyCount);
                            track.scales.reserve(keyCount);
                            for (u32 k = 0; k < keyCount; ++k)
                            {
                                float time = readF32(data);
                                float px = readF32(data), py = readF32(data), pz = readF32(data);
                                float qx = readF32(data), qy = readF32(data), qz = readF32(data), qw = readF32(data);
                                float sx = readF32(data), sy = readF32(data), sz = readF32(data);
                                track.times.push_back(time);
                                track.positions.push_back(Vec3(px, py, pz));
                                track.rotations.push_back(Quaternion(qx, qy, qz, qw));
                                track.scales.push_back(Vec3(sx, sy, sz));
                            }
                        }
                        data.seek(static_cast<long long>(nestedEnd));
                    }

                    if (track.bone >= 0)
                        outClip->tracks().push_back(std::move(track));
                }

                data.seek(static_cast<long long>(chunkEnd));
            }

            if (!haveInfo)
            {
                Log::error("MCFReader: '%s' has no CHUNK_INFO", filename.c_str());
                return false;
            }
            if (droppedChannels > 0)
                Log::error("MCFReader: '%s' dropped %d channel(s) with unknown bone names",
                           filename.c_str(), droppedChannels);
            return true;
        }

        namespace
        {
            // One CHUNK_SURF, decoded before it's turned into an Aurora SubMesh -
            // mirrors MeshFormat/viewer/src/MCFLoader.cpp's RawSurf, minus the
            // skinned-vertex bookkeeping that loader needs for CPU skinning
            // (Aurora skins on the GPU, so raw joints/weights go straight into
            // the interleaved vertex buffer instead).
            struct SkinJoints
            {
                u8 j[4];
            };
            struct SkinWeights
            {
                float w[4];
            };

            struct RawSurf
            {
                u32 matIndex = 0, flags = 0;
                std::vector<u8> vbuf;
                u32 vbufVCount = 0, vbufStride = 0;
                bool hasVbuf = false;
                std::vector<u32> indices;
                std::vector<SkinJoints> joints;
                std::vector<SkinWeights> weights;
                bool hasSkin = false;
            };

            // Reads one CHUNK_SURF's nested chunks (already positioned right
            // after matIndex/flags; caller passes the surf's own end offset).
            void readSurfBody(ByteArray &data, size_t surfEnd, RawSurf &s)
            {
                while (data.canRead(8) && data.tell() < surfEnd)
                {
                    u32 nestedId = data.readU32();
                    u32 nestedLength = data.readU32();
                    size_t nestedEnd = data.tell() + nestedLength;

                    if (nestedId == CHUNK_VBUF)
                    {
                        data.seek(4, ByteArray::SeekCurrent); // bufferIndex + pad[3]
                        s.vbufVCount = data.readU32();
                        s.vbufStride = data.readU32();
                        size_t payload = nestedEnd - data.tell();
                        s.vbuf.resize(payload);
                        if (payload > 0)
                            data.readBytes(s.vbuf.data(), payload);
                        s.hasVbuf = true;
                    }
                    else if (nestedId == CHUNK_IDXS)
                    {
                        u8 indexSize = data.readU8();
                        data.seek(3, ByteArray::SeekCurrent);
                        u32 count = data.readU32();
                        s.indices.reserve(count);
                        for (u32 i = 0; i < count; ++i)
                            s.indices.push_back(indexSize == 2 ? data.readU16() : data.readU32());
                    }
                    else if (nestedId == CHUNK_SKIN)
                    {
                        u32 skinVCount = data.readU32();
                        s.joints.reserve(skinVCount);
                        s.weights.reserve(skinVCount);
                        for (u32 i = 0; i < skinVCount; ++i)
                        {
                            SkinJoints j;
                            j.j[0] = data.readU8();
                            j.j[1] = data.readU8();
                            j.j[2] = data.readU8();
                            j.j[3] = data.readU8();
                            SkinWeights w;
                            w.w[0] = readF32(data);
                            w.w[1] = readF32(data);
                            w.w[2] = readF32(data);
                            w.w[3] = readF32(data);
                            s.joints.push_back(j);
                            s.weights.push_back(w);
                        }
                        s.hasSkin = true;
                    }

                    data.seek(static_cast<long long>(nestedEnd));
                }
            }
        } // namespace

        bool ReadMCFMesh(const std::string &filename, ByteArray &data, Mesh *outMesh,
                         std::vector<MCFMaterialInfo> *outMaterials, std::string *outSkeletonLink)
        {
            if (!outMesh)
                return false;
            if (!readHeader(filename, data, MCF_MESH_MAGIC))
                return false;

            std::vector<VdclElement> vdcl;
            u32 declStride = 0;
            std::vector<RawSurf> raws;
            if (outMaterials)
                outMaterials->clear();
            if (outSkeletonLink)
                outSkeletonLink->clear();

            while (data.canRead(8))
            {
                u32 chunkId = data.readU32();
                u32 chunkLength = data.readU32();
                size_t chunkEnd = data.tell() + chunkLength;

                if (chunkId == CHUNK_MATS)
                {
                    u32 count = data.readU32();
                    for (u32 i = 0; i < count; ++i)
                    {
                        MCFMaterialInfo m;
                        m.name = readCStr(data);
                        if (outMaterials)
                            outMaterials->push_back(std::move(m));
                    }
                }
                else if (chunkId == CHUNK_VDCL)
                {
                    u32 count = data.readU32();
                    vdcl.clear();
                    declStride = 0;
                    for (u32 i = 0; i < count; ++i)
                    {
                        VdclElement e;
                        e.semantic = data.readU8();
                        e.type = data.readU8();
                        e.buffer = data.readU8();
                        e.index = data.readU8();
                        e.offset = data.readU16();
                        u32 end = static_cast<u32>(e.offset) +
                                  (e.type == 5 ? 4u : (e.type == 4 ? 16u : (e.type == 3 ? 12u : (e.type == 2 ? 8u : 4u))));
                        if (end > declStride)
                            declStride = end;
                        vdcl.push_back(e);
                    }
                }
                else if (chunkId == CHUNK_SURF)
                {
                    RawSurf s;
                    s.matIndex = data.readU32();
                    s.flags = data.readU32();
                    readSurfBody(data, chunkEnd, s);
                    raws.push_back(std::move(s));
                }
                else if (chunkId == CHUNK_SKLI)
                {
                    std::string link = readCStr(data);
                    if (outSkeletonLink)
                        *outSkeletonLink = link;
                }

                data.seek(static_cast<long long>(chunkEnd));
            }

            if (raws.empty())
            {
                Log::error("MCFReader: '%s' has no CHUNK_SURF", filename.c_str());
                return false;
            }

            for (const RawSurf &rs : raws)
            {
                if (!rs.hasVbuf || rs.vbufVCount == 0)
                    continue;

                // Locate POSITION/NORMAL/TEXCOORD0 inside the file's own vertex
                // layout (CHUNK_VDCL) - authoring tools are free to order/pad
                // fields however they like, this reader just needs to find them.
                int posOff = -1, norOff = -1, uvOff = -1, tanOff = -1;
                for (const VdclElement &e : vdcl)
                {
                    if (e.semantic == MCFS_POSITION && posOff < 0)
                        posOff = e.offset;
                    else if (e.semantic == MCFS_NORMAL && norOff < 0)
                        norOff = e.offset;
                    else if (e.semantic == MCFS_TEXCOORD && e.index == 0 && uvOff < 0)
                        uvOff = e.offset;
                    else if (e.semantic == MCFS_TANGENT && tanOff < 0)
                        tanOff = e.offset;
                }
                const u32 srcStride = rs.vbufStride > 0 ? rs.vbufStride : declStride;
                const bool skinned = (rs.flags & MCFSURF_SKINNED) && rs.hasSkin &&
                                     rs.joints.size() == rs.vbufVCount;

                // Aurora renders POSITION+NORMAL+TEXCOORD0+TANGENT, plus (when
                // skinned) BLEND_WEIGHTS+BLEND_INDICES, in one VBO. Preserve an
                // authored/cached tangent channel; old MCF files without one are
                // upgraded in memory through generateTangents() below.
                const size_t dstStride = skinned ? (sizeof(float) * 8 + sizeof(float) * 4 + sizeof(float) * 4 + 4)
                                                 : (sizeof(float) * 8 + sizeof(float) * 4);
                std::vector<u8> dst(dstStride * rs.vbufVCount);

                for (u32 v = 0; v < rs.vbufVCount; ++v)
                {
                    const u8 *row = rs.vbuf.data() + static_cast<size_t>(v) * srcStride;
                    u8 *out = dst.data() + static_cast<size_t>(v) * dstStride;

                    float px = 0.f, py = 0.f, pz = 0.f;
                    if (posOff >= 0)
                    {
                        std::memcpy(&px, row + posOff, 4);
                        std::memcpy(&py, row + posOff + 4, 4);
                        std::memcpy(&pz, row + posOff + 8, 4);
                    }
                    float nx = 0.f, ny = 1.f, nz = 0.f;
                    if (norOff >= 0)
                    {
                        std::memcpy(&nx, row + norOff, 4);
                        std::memcpy(&ny, row + norOff + 4, 4);
                        std::memcpy(&nz, row + norOff + 8, 4);
                    }
                    float u = 0.f, uvv = 0.f;
                    if (uvOff >= 0)
                    {
                        std::memcpy(&u, row + uvOff, 4);
                        std::memcpy(&uvv, row + uvOff + 4, 4);
                    }

                    float *fout = reinterpret_cast<float *>(out);
                    fout[0] = px;
                    fout[1] = py;
                    fout[2] = pz;
                    fout[3] = nx;
                    fout[4] = ny;
                    fout[5] = nz;
                    fout[6] = u;
                    fout[7] = uvv;
                    if (tanOff >= 0)
                        std::memcpy(out + sizeof(float) * 8, row + tanOff, sizeof(float) * 4);

                    if (skinned)
                    {
                        const SkinJoints &j = rs.joints[v];
                        const SkinWeights &w = rs.weights[v];
                        std::memcpy(out + sizeof(float) * 12, w.w, sizeof(float) * 4);
                        out[sizeof(float) * 12 + sizeof(float) * 4 + 0] = j.j[0];
                        out[sizeof(float) * 12 + sizeof(float) * 4 + 1] = j.j[1];
                        out[sizeof(float) * 12 + sizeof(float) * 4 + 2] = j.j[2];
                        out[sizeof(float) * 12 + sizeof(float) * 4 + 3] = j.j[3];
                    }
                }

                SubMesh *sm = outMesh->createSubMesh();
                if (outMaterials && rs.matIndex < outMaterials->size())
                    sm->materialName = (*outMaterials)[rs.matIndex].name;

                VertexDeclaration *decl = sm->vertexData->vertexDeclaration;
                decl->addElement(0, 0, VET_FLOAT3, VES_POSITION);
                decl->addElement(0, sizeof(float) * 3, VET_FLOAT3, VES_NORMAL);
                decl->addElement(0, sizeof(float) * 6, VET_FLOAT2, VES_TEXTURE_COORDINATES, 0);
                decl->addElement(0, sizeof(float) * 8, VET_FLOAT4, VES_TANGENT);
                if (skinned)
                {
                    decl->addElement(0, sizeof(float) * 12, VET_FLOAT4, VES_BLEND_WEIGHTS);
                    decl->addElement(0, sizeof(float) * 12 + sizeof(float) * 4, VET_UBYTE4, VES_BLEND_INDICES);
                }

                sm->vertexData->vertexCount = rs.vbufVCount;
                HardwareVertexBuffer *vb = new HardwareVertexBuffer(dstStride, rs.vbufVCount, HBU_STATIC);
                vb->lock();
                std::memcpy(vb->getDataPtr(), dst.data(), dst.size());
                vb->unlock();
                sm->vertexData->vertexBufferBinding->setBinding(0, vb);

                bool need32 = rs.indices.size() > 0xFFFF || rs.vbufVCount > 0xFFFF;
                HardwareIndexBuffer::IndexType idxType = need32 ? HardwareIndexBuffer::IT_32BIT : HardwareIndexBuffer::IT_16BIT;
                HardwareIndexBuffer *ib = new HardwareIndexBuffer(idxType, rs.indices.size(), HBU_STATIC);
                ib->lock();
                if (need32)
                {
                    std::memcpy(ib->getDataPtr(), rs.indices.data(), rs.indices.size() * sizeof(u32));
                }
                else
                {
                    uint16_t *idst = static_cast<uint16_t *>(ib->getDataPtr());
                    for (size_t i = 0; i < rs.indices.size(); ++i)
                        idst[i] = static_cast<uint16_t>(rs.indices[i]);
                }
                ib->unlock();
                sm->indexData->indexCount = rs.indices.size();
                sm->indexData->indexBuffer = ib;

                if (tanOff < 0)
                    MeshManager::getSingleton().generateTangents(sm);
            }

            return true;
        }

    } // namespace Scene
} // namespace Aurora
