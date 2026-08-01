#include "Aurora/ByteArray.h"
#include "Aurora/Log.h"
#include <cstring>
#include <cstdlib>

namespace Aurora
{

ByteArray::ByteArray()
    : mData(nullptr), mSize(0), mCapacity(0), mOwns(false), mPos(0)
{
}

ByteArray::ByteArray(size_t size)
    : mData(static_cast<uint8*>(std::malloc(size))), mSize(size), mCapacity(size), mOwns(true), mPos(0)
{
}

ByteArray::ByteArray(uint8* data, size_t size, bool takeOwnership)
    : mData(data), mSize(size), mCapacity(size), mOwns(takeOwnership), mPos(0)
{
}

ByteArray::~ByteArray()
{
    if (mOwns && mData)
        std::free(mData);
}

ByteArray::ByteArray(ByteArray&& other) noexcept
    : mData(other.mData), mSize(other.mSize), mCapacity(other.mCapacity), mOwns(other.mOwns), mPos(other.mPos)
{
    other.mData = nullptr;
    other.mSize = 0;
    other.mCapacity = 0;
    other.mOwns = false;
    other.mPos = 0;
}

ByteArray& ByteArray::operator=(ByteArray&& other) noexcept
{
    if (this != &other)
    {
        if (mOwns && mData)
            std::free(mData);
        mData = other.mData;
        mSize = other.mSize;
        mCapacity = other.mCapacity;
        mOwns = other.mOwns;
        mPos = other.mPos;
        other.mData = nullptr;
        other.mSize = 0;
        other.mCapacity = 0;
        other.mOwns = false;
        other.mPos = 0;
    }
    return *this;
}

void ByteArray::ensureCapacity(size_t neededTotal)
{
    if (neededTotal <= mCapacity) return;

    if (mData && !mOwns)
    {
        Log::error("ByteArray: can't grow a non-owning view past its original capacity");
        return;
    }

    size_t newCapacity = mCapacity == 0 ? 64 : mCapacity;
    while (newCapacity < neededTotal) newCapacity *= 2;

    uint8* newData = static_cast<uint8*>(std::realloc(mData, newCapacity));
    if (!newData)
    {
        Log::error("ByteArray: out of memory growing to %zu bytes", newCapacity);
        return;
    }
    mData = newData;
    mCapacity = newCapacity;
    mOwns = true;
}

void ByteArray::reserve(size_t capacity)
{
    ensureCapacity(capacity);
}

void ByteArray::clear()
{
    mSize = 0;
    mPos = 0;
}

void ByteArray::seek(long long offset, SeekOrigin origin)
{
    long long base = 0;
    switch (origin)
    {
        case SeekBegin:   base = 0; break;
        case SeekCurrent: base = (long long)mPos; break;
        case SeekEnd:     base = (long long)mSize; break;
    }

    long long newPos = base + offset;
    mPos = newPos < 0 ? 0 : (size_t)newPos;
}

uint8 ByteArray::readU8() { uint8 v = 0; readBytes(&v, 1); return v; }
uint16 ByteArray::readU16() { uint16 v = 0; readBytes(&v, 2); return v; }
uint32 ByteArray::readU32() { uint32 v = 0; readBytes(&v, 4); return v; }
bool ByteArray::readBool() { uint8 v = 0; readBytes(&v, 1); return v != 0; }
char ByteArray::readChar() { char v = 0; readBytes(&v, 1); return v; }

std::string ByteArray::readString()
{
    std::string s;
    while (mPos < mSize && mData[mPos] != '\n')
        s.push_back((char)mData[mPos++]);
    if (mPos < mSize) ++mPos; // consume the newline
    return s;
}

std::string ByteArray::readString(size_t length)
{
    std::string s;
    if (length == 0) return s;
    s.resize(length);
    readBytes(&s[0], length);
    return s;
}

void ByteArray::readBytes(void* dst, size_t n)
{
    if (!canRead(n))
    {
        Log::error("ByteArray: read past end of buffer");
        memset(dst, 0, n);
        mPos = mSize;
        return;
    }
    memcpy(dst, mData + mPos, n);
    mPos += n;
}

void ByteArray::writeU8(uint8 v) { writeBytes(&v, 1); }
void ByteArray::writeU16(uint16 v) { writeBytes(&v, 2); }
void ByteArray::writeU32(uint32 v) { writeBytes(&v, 4); }
void ByteArray::writeBool(bool v) { uint8 b = v ? 1 : 0; writeBytes(&b, 1); }
void ByteArray::writeChar(char v) { writeBytes(&v, 1); }

void ByteArray::writeString(const std::string& s)
{
    if (!s.empty()) writeBytes(s.data(), s.size());
}

void ByteArray::writeLine(const std::string& s)
{
    writeString(s);
    writeU8((uint8)'\n');
}

void ByteArray::writeBytes(const void* src, size_t n)
{
    if (n == 0) return;

    ensureCapacity(mPos + n);
    if (mPos + n > mCapacity)
        return; // ensureCapacity already logged why (non-owning view, out of room)

    memcpy(mData + mPos, src, n);
    mPos += n;
    if (mPos > mSize) mSize = mPos;
}

} // namespace Aurora
