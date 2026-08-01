#ifndef __VertexData_H__
#define __VertexData_H__

#include "HardwareBuffer.h"
#include "VertexDeclaration.h"
#include "Aurora/OpenGL.h"
#include <map>
#include <memory>

namespace Aurora
{

class VertexBufferBinding
{
public:
    ~VertexBufferBinding()
    {
        for (auto& kv : mBindings) delete kv.second;
    }

    // Release GL buffers owned by this binding (memory freed in destructor).
    void release()
    {
        for (auto& kv : mBindings) kv.second->release();
    }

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

    // Release GL buffers held by this vertex data (memory freed in destructor).
    void release()
    {
        vertexBufferBinding->release();
        if (mVAO) { glDeleteVertexArrays(1, &mVAO); mVAO = 0; }
    }

    // Lazily creates and returns a VAO that encapsulates this vertex
    // data's VBO bindings + attribute configuration.  Once created, the
    // caller just glBindVertexArray(getVAO()) instead of re-issuing
    // glEnableVertexAttribArray / glVertexAttribPointer for every draw call.
    // Returns 0 if creation fails — caller falls back to the slow path.
    GLuint getVAO() const;

    size_t vertexStart;
    size_t vertexCount;
    VertexDeclaration* vertexDeclaration;
    VertexBufferBinding* vertexBufferBinding;

    mutable GLuint mVAO = 0;
    mutable bool mVaoFailed = false;
};

class IndexData
{
public:
    IndexData()
        : indexStart(0), indexCount(0), indexBuffer(nullptr) {}

    ~IndexData()
    {
        delete indexBuffer;
    }

    // Release the GL index buffer (memory freed in destructor).
    void release()
    {
        if (indexBuffer) indexBuffer->release();
    }

    size_t indexStart;
    size_t indexCount;
    HardwareIndexBuffer* indexBuffer;
};

} // namespace Aurora

#endif
