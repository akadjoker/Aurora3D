#include "MCFWriter.h"
#include "MCFMeshFormat.hpp"
#include "Aurora/Mesh.h"
#include "Aurora/HardwareBuffer.h"
#include "Aurora/FileSystem.h"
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

            struct Writer
            {
                std::vector<uint8_t> bytes;
                void u8v(uint8_t v) { bytes.push_back(v); }
                void u16v(uint16_t v) { raw(&v, sizeof(v)); }
                void u32v(uint32_t v) { raw(&v, sizeof(v)); }
                void f32v(float v) { raw(&v, sizeof(v)); }
                void raw(const void *data, size_t size)
                {
                    const uint8_t *p = static_cast<const uint8_t *>(data);
                    bytes.insert(bytes.end(), p, p + size);
                }
                void cstr(const std::string &s)
                {
                    raw(s.data(), s.size());
                    u8v(0);
                }
                void chunk(uint32_t id, const Writer &payload)
                {
                    u32v(id);
                    u32v(static_cast<uint32_t>(payload.bytes.size()));
                    raw(payload.bytes.data(), payload.bytes.size());
                }
            };

            bool findElement(const VertexData *vd, VertexElementSemantic semantic,
                             const VertexElement *&element, const HardwareVertexBuffer *&buffer)
            {
                for (const VertexElement &e : vd->vertexDeclaration->getElements())
                {
                    if (e.semantic != semantic || (semantic == VES_TEXTURE_COORDINATES && e.index != 0))
                        continue;
                    buffer = vd->vertexBufferBinding->getBuffer(e.source);
                    element = &e;
                    return buffer != nullptr;
                }
                element = nullptr;
                buffer = nullptr;
                return false;
            }

            void readFloats(const VertexData *vd, const VertexElement *element,
                            const HardwareVertexBuffer *buffer, size_t vertex,
                            float *output, size_t count)
            {
                std::memset(output, 0, count * sizeof(float));
                if (!element || !buffer)
                    return;
                const uint8_t *base = static_cast<const uint8_t *>(buffer->getShadowData());
                const uint8_t *src = base + (vd->vertexStart + vertex) * buffer->getVertexSize() + element->offset;
                const size_t available = static_cast<size_t>(element->getComponentCount());
                std::memcpy(output, src, sizeof(float) * (count < available ? count : available));
            }

        } // namespace

        bool WriteMCFMesh(const Mesh *mesh, const std::string &path)
        {
            if (!mesh || mesh->getSubMeshes().empty())
                return false;

            // Named submeshes sharing a name dedupe to one slot, same as
            // before. Unnamed ones each get their own auto-generated
            // "material0", "material1", ... slot instead of being collapsed
            // together under one shared "default" - each surface keeps its
            // own identity so the sibling .materials.json can assign each a
            // distinct material later.
            std::vector<std::string> materialNames;
            std::map<std::string, uint32_t> materialIndices;
            std::vector<uint32_t> surfaceMaterialIndex;
            int anonCount = 0;
            for (const SubMesh *surface : mesh->getSubMeshes())
            {
                std::string name = surface->materialName;
                if (name.empty())
                {
                    name = "material" + std::to_string(anonCount++);
                    const uint32_t idx = static_cast<uint32_t>(materialNames.size());
                    materialIndices[name] = idx;
                    materialNames.push_back(name);
                    surfaceMaterialIndex.push_back(idx);
                    continue;
                }
                auto it = materialIndices.find(name);
                if (it == materialIndices.end())
                {
                    const uint32_t idx = static_cast<uint32_t>(materialNames.size());
                    materialIndices[name] = idx;
                    materialNames.push_back(name);
                    surfaceMaterialIndex.push_back(idx);
                }
                else
                {
                    surfaceMaterialIndex.push_back(it->second);
                }
            }

            Writer file;
            file.u32v(MCF_MESH_MAGIC);
            file.u32v(MCF_VERSION);
            file.u32v(0);

            Writer mats;
            mats.u32v(static_cast<uint32_t>(materialNames.size()));
            for (const std::string &name : materialNames)
                mats.cstr(name);
            file.chunk(CHUNK_MATS, mats);

            // Canonical cached layout. Source meshes may use any number of streams;
            // the cache deliberately flattens them for fast loading.
            Writer declaration;
            declaration.u32v(4);
            declaration.u8v(MCFS_POSITION);
            declaration.u8v(MCFT_FLOAT3);
            declaration.u8v(0);
            declaration.u8v(0);
            declaration.u16v(0);
            declaration.u8v(MCFS_NORMAL);
            declaration.u8v(MCFT_FLOAT3);
            declaration.u8v(0);
            declaration.u8v(0);
            declaration.u16v(12);
            declaration.u8v(MCFS_TEXCOORD);
            declaration.u8v(MCFT_FLOAT2);
            declaration.u8v(0);
            declaration.u8v(0);
            declaration.u16v(24);
            declaration.u8v(MCFS_TANGENT);
            declaration.u8v(MCFT_FLOAT4);
            declaration.u8v(0);
            declaration.u8v(0);
            declaration.u16v(32);
            file.chunk(CHUNK_VDCL, declaration);

            constexpr uint32_t stride = 48;
            size_t surfIndex = 0;
            for (const SubMesh *surface : mesh->getSubMeshes())
            {
                // surfaceMaterialIndex was built over ALL submeshes (see above),
                // so this counts every one regardless of the skip below to stay
                // aligned with it.
                const uint32_t materialIndex = surfaceMaterialIndex[surfIndex++];
                if (!surface || !surface->vertexData || !surface->indexData)
                    continue;
                const VertexData *vd = surface->vertexData;
                const VertexElement *pos = nullptr, *normal = nullptr, *uv = nullptr, *tangent = nullptr;
                const HardwareVertexBuffer *posBuf = nullptr, *normalBuf = nullptr, *uvBuf = nullptr, *tangentBuf = nullptr;
                if (!findElement(vd, VES_POSITION, pos, posBuf))
                    return false;
                findElement(vd, VES_NORMAL, normal, normalBuf);
                findElement(vd, VES_TEXTURE_COORDINATES, uv, uvBuf);
                findElement(vd, VES_TANGENT, tangent, tangentBuf);

                Writer vertexPayload;
                vertexPayload.u8v(0);
                vertexPayload.u8v(0);
                vertexPayload.u8v(0);
                vertexPayload.u8v(0);
                vertexPayload.u32v(static_cast<uint32_t>(vd->vertexCount));
                vertexPayload.u32v(stride);
                for (size_t v = 0; v < vd->vertexCount; ++v)
                {
                    float p[3], n[3] = {0, 1, 0}, tex[2], tan[4] = {1, 0, 0, 1};
                    readFloats(vd, pos, posBuf, v, p, 3);
                    if (normal)
                        readFloats(vd, normal, normalBuf, v, n, 3);
                    readFloats(vd, uv, uvBuf, v, tex, 2);
                    if (tangent)
                        readFloats(vd, tangent, tangentBuf, v, tan, 4);
                    vertexPayload.raw(p, sizeof(p));
                    vertexPayload.raw(n, sizeof(n));
                    vertexPayload.raw(tex, sizeof(tex));
                    vertexPayload.raw(tan, sizeof(tan));
                }

                std::vector<unsigned int> indices;
                surface->getIndices(indices);
                const bool use32 = indices.size() > 0xFFFF || vd->vertexCount > 0xFFFF;
                Writer indexPayload;
                indexPayload.u8v(use32 ? 4 : 2);
                indexPayload.u8v(0);
                indexPayload.u8v(0);
                indexPayload.u8v(0);
                indexPayload.u32v(static_cast<uint32_t>(indices.size()));
                for (unsigned int index : indices)
                {
                    if (use32)
                        indexPayload.u32v(index);
                    else
                        indexPayload.u16v(static_cast<uint16_t>(index));
                }

                Writer surf;
                surf.u32v(materialIndex);
                surf.u32v(0);
                surf.chunk(CHUNK_VBUF, vertexPayload);
                surf.chunk(CHUNK_IDXS, indexPayload);
                file.chunk(CHUNK_SURF, surf);
            }

            ByteArray view(file.bytes.data(), file.bytes.size(), false);
            if (!FileSystem::getSingleton().writeBinary(path, view))
            {
                Log::error("MCFWriter: failed to write '%s'", path.c_str());
                return false;
            }
            return true;
        }

    }
}
