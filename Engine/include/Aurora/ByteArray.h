/** ****************************************************************************
  Aurora Engine - simple byte array / buffer view.
**************************************************************************** */
#ifndef __Aurora_ByteArray_H__
#define __Aurora_ByteArray_H__

#include "Aurora/Types.h"
#include <cstring>
#include <cstdlib>

namespace Aurora
{

class ByteArray
{
public:
    ByteArray() : mData(nullptr), mSize(0), mOwns(false) {}

    explicit ByteArray(size_t size)
        : mData(static_cast<uint8*>(std::malloc(size))), mSize(size), mOwns(true)
    {
    }

    ByteArray(uint8* data, size_t size, bool takeOwnership = false)
        : mData(data), mSize(size), mOwns(takeOwnership)
    {
    }

    ~ByteArray()
    {
        if (mOwns && mData)
            std::free(mData);
    }

    ByteArray(const ByteArray&) = delete;
    ByteArray& operator=(const ByteArray&) = delete;

    ByteArray(ByteArray&& other) noexcept
        : mData(other.mData), mSize(other.mSize), mOwns(other.mOwns)
    {
        other.mData = nullptr;
        other.mSize = 0;
        other.mOwns = false;
    }

    ByteArray& operator=(ByteArray&& other) noexcept
    {
        if (this != &other)
        {
            if (mOwns && mData)
                std::free(mData);
            mData = other.mData;
            mSize = other.mSize;
            mOwns = other.mOwns;
            other.mData = nullptr;
            other.mSize = 0;
            other.mOwns = false;
        }
        return *this;
    }

    uint8* data() const { return mData; }
    size_t size() const { return mSize; }
    bool empty() const { return mSize == 0; }

    uint8& operator[](size_t i) { return mData[i]; }
    const uint8& operator[](size_t i) const { return mData[i]; }

    void releaseOwnership()
    {
        mOwns = false;
    }

private:
    uint8* mData;
    size_t mSize;
    bool mOwns;
};

} // namespace Aurora

#endif
