#ifndef __VertexBuffer_H__
#define __VertexBuffer_H__

#include "Aurora/OpenGL.h"
#include <vector>
#include <cstddef>

namespace Aurora
{

enum Usage
{
    HBU_STATIC = GL_STATIC_DRAW,
    HBU_DYNAMIC = GL_DYNAMIC_DRAW,
    HBU_STREAM = GL_STREAM_DRAW
};

class HardwareBuffer
{
public:
    HardwareBuffer(GLenum target, size_t sizeInBytes, Usage usage);
    virtual ~HardwareBuffer();

    void lock();
    void unlock();
    void* getDataPtr() { return mDataPtr; }
    const void* getDataPtr() const { return mDataPtr; }

    // Read-only peek at the CPU-side shadow copy without a lock()/unlock()
    // cycle (no re-upload triggered). The shadow buffer always mirrors the
    // last data written, so this is safe to use any time - e.g. for picking
    // or bounding box computation.
    const void* getShadowData() const { return mShadowBuffer.data(); }

    size_t getSizeInBytes() const { return mSizeInBytes; }
    GLuint getGLBuffer() const { return mBufferId; }

    void bind() const;
    void uploadToGPU();  // called once between lock/unlock or after unlock

    // Release the GL buffer through the state cache. Called by the owner while
    // the GL context is alive; the destructor never touches GL.
    void release();

protected:
    GLuint mBufferId;
    GLenum mTarget;
    size_t mSizeInBytes;
    Usage mUsage;
    std::vector<unsigned char> mShadowBuffer;
    void* mDataPtr;
    bool mLocked;
};

class HardwareVertexBuffer : public HardwareBuffer
{
public:
    HardwareVertexBuffer(size_t vertexSize, size_t numVertices, Usage usage)
        : HardwareBuffer(GL_ARRAY_BUFFER, vertexSize * numVertices, usage),
          mVertexSize(vertexSize), mNumVertices(numVertices) {}

    size_t getVertexSize() const { return mVertexSize; }
    size_t getNumVertices() const { return mNumVertices; }

private:
    size_t mVertexSize;
    size_t mNumVertices;
};

class HardwareIndexBuffer : public HardwareBuffer
{
public:
    enum IndexType { IT_16BIT = GL_UNSIGNED_SHORT, IT_32BIT = GL_UNSIGNED_INT };

    HardwareIndexBuffer(IndexType idxType, size_t numIndexes, Usage usage)
        : HardwareBuffer(GL_ELEMENT_ARRAY_BUFFER,
                          numIndexes * (idxType == IT_16BIT ? 2 : 4), usage),
          mIndexType(idxType), mNumIndexes(numIndexes) {}

    IndexType getType() const { return mIndexType; }
    size_t getNumIndexes() const { return mNumIndexes; }

private:
    IndexType mIndexType;
    size_t mNumIndexes;
};

} // namespace Aurora

#endif
