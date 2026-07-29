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
    return (type == VET_UBYTE4);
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

static int semanticToAttribIndex(VertexElementSemantic sem, unsigned short index)
{
    switch (sem)
    {
        case VES_POSITION: return 0;
        case VES_NORMAL:   return 1;
        case VES_COLOR:    return 2;
        case VES_TEXTURE_COORDINATES: return 3 + index;
        case VES_TANGENT:  return 8;
    }
    return 0;
}

void VertexDeclaration::bind(unsigned short source, size_t vertexSize, const HardwareVertexBuffer* buffer) const
{
    buffer->bind();
    for (const auto& e : mElements)
    {
        if (e.source != source) continue;
        int loc = semanticToAttribIndex(e.semantic, e.index);
        glEnableVertexAttribArray(loc);
        glVertexAttribPointer(loc, e.getComponentCount(), e.getGLType(),
                              e.getNormalized() ? GL_TRUE : GL_FALSE,
                              static_cast<GLsizei>(vertexSize),
                              reinterpret_cast<const void*>(e.offset));
    }
}

} // namespace Aurora
