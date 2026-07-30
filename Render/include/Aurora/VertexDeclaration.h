#ifndef __VertexDeclaration_H__
#define __VertexDeclaration_H__

#include "Aurora/OpenGL.h"
#include <vector>
#include <cstddef>

namespace Aurora
{

enum VertexElementSemantic
{
    VES_POSITION = 0,
    VES_NORMAL,
    VES_TEXTURE_COORDINATES,
    VES_COLOR,
    VES_TANGENT,
    VES_BLEND_WEIGHTS,  // skeletal skinning: per-vertex bone weights (VET_FLOAT4)
    VES_BLEND_INDICES   // skeletal skinning: per-vertex bone indices (VET_UBYTE4)
};

class HardwareVertexBuffer;  // forward declaration

enum VertexElementType
{
    VET_FLOAT1 = 1,
    VET_FLOAT2 = 2,
    VET_FLOAT3 = 3,
    VET_FLOAT4 = 4,
    VET_UBYTE4 = 5
};

struct VertexElement
{
    unsigned short source;      // buffer binding index
    size_t offset;              // offset in bytes within the vertex
    VertexElementType type;
    VertexElementSemantic semantic;
    unsigned short index;       // texture coordinate set, color index, etc.

    VertexElement(unsigned short src, size_t off, VertexElementType t,
                  VertexElementSemantic sem, unsigned short idx = 0)
        : source(src), offset(off), type(t), semantic(sem), index(idx) {}

    int getComponentCount() const;
    GLenum getGLType() const;
    bool getNormalized() const;
};

class VertexDeclaration
{
public:
    VertexDeclaration() {}

    void addElement(unsigned short source, size_t offset, VertexElementType type,
                    VertexElementSemantic semantic, unsigned short index = 0);
    const std::vector<VertexElement>& getElements() const { return mElements; }
    size_t getVertexSize(unsigned short source) const;

    void bind(unsigned short source, size_t vertexSize, const HardwareVertexBuffer* buffer) const;

    // Single source of truth for shader attribute locations - used by both
    // bind() here and RenderSystem's attrib disable pass, so adding a new
    // semantic only ever means touching this one function.
    static int getAttribLocation(VertexElementSemantic semantic, unsigned short index);

private:
    std::vector<VertexElement> mElements;
};

} // namespace Aurora

#endif
