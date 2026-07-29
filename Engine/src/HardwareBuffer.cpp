/** ****************************************************************************
  HardwareBuffer implementation.
**************************************************************************** */
#include "Aurora/HardwareBuffer.h"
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
    if (mBufferId)
        glDeleteBuffers(1, &mBufferId);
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
    glBindBuffer(mTarget, mBufferId);
}

void HardwareBuffer::uploadToGPU()
{
    bind();
    glBufferData(mTarget, mSizeInBytes, mShadowBuffer.data(), mUsage);
}

} // namespace Aurora
