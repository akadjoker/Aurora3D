/** ****************************************************************************
  HardwareBuffer implementation.
**************************************************************************** */
#include "Aurora/HardwareBuffer.h"
#include "Aurora/GLStateCacheManager.h"
#include <cstring>

namespace Aurora
{

HardwareBuffer::HardwareBuffer(GLenum target, size_t sizeInBytes, Usage usage)
    : mBufferId(0), mTarget(target), mSizeInBytes(sizeInBytes), mUsage(usage),
      mDataPtr(nullptr), mLocked(false)
{
    glGenBuffers(1, &mBufferId);
    mShadowBuffer.resize(sizeInBytes);
}

HardwareBuffer::~HardwareBuffer()
{
    // GL handle is freed via release(); the destructor only frees CPU memory.
}

void HardwareBuffer::release()
{
    if (mBufferId)
    {
        GLStateCacheManager::getSingleton().deleteGLBuffer(mTarget, mBufferId);
        mBufferId = 0;
    }
}

void HardwareBuffer::lock()
{
    mLocked = true;
    mDataPtr = mShadowBuffer.data();
}

void HardwareBuffer::unlock()
{
    mLocked = false;
    mDataPtr = nullptr;
    uploadToGPU();
}

void HardwareBuffer::bind() const
{
    GLStateCacheManager::getSingleton().bindGLBuffer(mTarget, mBufferId);
}

void HardwareBuffer::uploadToGPU()
{
    bind();
    glBufferData(mTarget, mSizeInBytes, mShadowBuffer.data(), mUsage);
}

} // namespace Aurora
