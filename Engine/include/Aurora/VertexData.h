/** ****************************************************************************
  Aurora-style VertexData / IndexData containers.
**************************************************************************** */
#ifndef __VertexData_H__
#define __VertexData_H__

#include "HardwareBuffer.h"
#include "VertexDeclaration.h"
#include <map>
#include <memory>

namespace Aurora
{

class VertexBufferBinding
{
public:
    void setBinding(unsigned short index, HardwareVertexBuffer* buffer);
    HardwareVertexBuffer* getBuffer(unsigned short index) const;
    const std::map<unsigned short, HardwareVertexBuffer*>& getBindings() const { return mBindings; }

private:
    std::map<unsigned short, HardwareVertexBuffer*> mBindings;
};

class VertexData
{
public:
    VertexData()
        : vertexStart(0), vertexCount(0), vertexDeclaration(new VertexDeclaration()),
          vertexBufferBinding(new VertexBufferBinding()) {}

    ~VertexData()
    {
        delete vertexDeclaration;
        delete vertexBufferBinding;
    }

    size_t vertexStart;
    size_t vertexCount;
    VertexDeclaration* vertexDeclaration;
    VertexBufferBinding* vertexBufferBinding;
};

class IndexData
{
public:
    IndexData()
        : indexStart(0), indexCount(0), indexBuffer(nullptr) {}

    size_t indexStart;
    size_t indexCount;
    HardwareIndexBuffer* indexBuffer;
};

} // namespace Aurora

#endif
