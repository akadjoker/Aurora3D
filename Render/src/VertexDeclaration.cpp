/** ****************************************************************************
  VertexDeclaration implementation.
**************************************************************************** */
#include "Aurora/VertexDeclaration.h"
#include "Aurora/HardwareBuffer.h"
#include <map>

namespace Aurora
{

int VertexElement::getComponentCount() const
{
    switch (type)
    {
        case VET_FLOAT1: return 1;
        case VET_FLOAT2: return 2;
        case VET_FLOAT3: return 3;
        case VET_FLOAT4: return 4;
        case VET_UBYTE4: return 4;
    }
    return 0;
}

GLenum VertexElement::getGLType() const
{
    switch (type)
    {
        case VET_FLOAT1:
        case VET_FLOAT2:
        case VET_FLOAT3:
        case VET_FLOAT4:
            return GL_FLOAT;
        case VET_UBYTE4:
            return GL_UNSIGNED_BYTE;
    }
    return GL_FLOAT;
}

bool VertexElement::getNormalized() const
{
    // VET_UBYTE4 is shared by VES_COLOR (wants bytes mapped to [0,1] in the
    // shader) and VES_BLEND_INDICES (raw bone indices - normalizing those
    // would corrupt them, e.g. index 3 would arrive as 3/255 instead of 3.0).
    return (type == VET_UBYTE4) && (semantic != VES_BLEND_INDICES);
}

void VertexDeclaration::addElement(unsigned short source, size_t offset, VertexElementType type,
                                 VertexElementSemantic semantic, unsigned short index)
{
    mElements.emplace_back(source, offset, type, semantic, index);
}

size_t VertexDeclaration::getVertexSize(unsigned short source) const
{
    size_t size = 0;
    for (const auto& e : mElements)
    {
        if (e.source != source) continue;
        size_t compSize = (e.getGLType() == GL_UNSIGNED_BYTE) ? 1 : sizeof(float);
        size_t elemSize = compSize * e.getComponentCount();
        size_t end = e.offset + elemSize;
        if (end > size) size = end;
    }
    return size;
}

int VertexDeclaration::getAttribLocation(VertexElementSemantic semantic, unsigned short index)
{
    switch (semantic)
    {
        case VES_POSITION:            return 0;
        case VES_NORMAL:               return 1;
        case VES_COLOR:                return 2;
        case VES_TEXTURE_COORDINATES:  return 3 + index; // occupies 3..7 (5 UV sets)
        case VES_TANGENT:               return 8;
        case VES_BLEND_WEIGHTS:        return 9;
        case VES_BLEND_INDICES:        return 10;
    }
    return 0;
}

void VertexDeclaration::bind(unsigned short source, size_t vertexSize, const HardwareVertexBuffer* buffer) const
{
    buffer->bind();
    for (const auto& e : mElements)
    {
        if (e.source != source) continue;
        int loc = getAttribLocation(e.semantic, e.index);
        glEnableVertexAttribArray(loc);
        glVertexAttribPointer(loc, e.getComponentCount(), e.getGLType(),
                              e.getNormalized() ? GL_TRUE : GL_FALSE,
                              static_cast<GLsizei>(vertexSize),
                              reinterpret_cast<const void*>(e.offset));
    }
}

} // namespace Aurora
