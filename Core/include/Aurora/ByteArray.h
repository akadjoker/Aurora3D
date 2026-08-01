/** ****************************************************************************
  Aurora Engine - byte buffer with a sequential read/write cursor. Doubles as
  a binary file reader (chunk-based formats like Ogre's .mesh) and as a
  growable byte-stream writer/serializer, sharing one cursor: a fresh
  instance is normally used for one purpose at a time (read everything, or
  write everything), though seek() + write lets you patch bytes in place too.
**************************************************************************** */
#ifndef __Aurora_ByteArray_H__
#define __Aurora_ByteArray_H__

#include "Aurora/Types.h"
#include <string>

namespace Aurora
{

class ByteArray
{
public:
    ByteArray();

    // Pre-sized and owning - mSize/mCapacity both equal `size`. For "read
    // exactly this many bytes into a fresh buffer" callers (see
    // FileSystem::readBinary()).
    explicit ByteArray(size_t size);

    // Wraps existing memory. Non-owning by default (view only - writes
    // within the existing size succeed, but nothing here will ever
    // free/realloc it); pass takeOwnership=true to hand it over instead.
    ByteArray(uint8* data, size_t size, bool takeOwnership = false);

    ~ByteArray();

    ByteArray(const ByteArray&) = delete;
    ByteArray& operator=(const ByteArray&) = delete;

    ByteArray(ByteArray&& other) noexcept;
    ByteArray& operator=(ByteArray&& other) noexcept;

    uint8* data() const { return mData; }
    size_t size() const { return mSize; }   // logical length (bytes valid/written)
    bool empty() const { return mSize == 0; }

    uint8& operator[](size_t i) { return mData[i]; }
    const uint8& operator[](size_t i) const { return mData[i]; }

    void releaseOwnership() { mOwns = false; }

    // Grows the backing allocation to at least `capacity` bytes without
    // changing size()/tell() - use before a burst of writeBytes() calls to
    // avoid repeated reallocation. No-op on a non-owning view.
    void reserve(size_t capacity);

    // Resets size() and the cursor to 0. Keeps the current allocation (and
    // its capacity) for reuse, same as std::vector::clear().
    void clear();

    // --- Sequential cursor, shared by both read and write ---
    size_t tell() const { return mPos; }
    bool canRead(size_t n) const { return mPos + n <= mSize; }

    enum SeekOrigin
    {
        SeekBegin,   // offset from byte 0 (matches the old seek(pos) behaviour)
        SeekCurrent, // offset from tell()
        SeekEnd      // offset from size() - negative offset seeks backward from the end
    };

    // Resulting position is clamped to 0 on the low end; no upper clamp, so
    // seeking past size() then writing is a valid way to extend the buffer.
    void seek(long long offset, SeekOrigin origin = SeekBegin);

    // --- Read ---
    uint8 readU8();
    uint16 readU16();
    uint32 readU32();
    bool readBool();
    char readChar();

    // '\n'-terminated, no length prefix, no null byte (Ogre .mesh string
    // convention - see OgreMeshReader).
    std::string readString();

    // Fixed-length read, regardless of content (no terminator handling).
    std::string readString(size_t length);

    void readBytes(void* dst, size_t n);

    // --- Write (appends at the cursor, growing the buffer if needed and
    // owned; seek() first to overwrite existing bytes in place instead) ---
    void writeU8(uint8 v);
    void writeU16(uint16 v);
    void writeU32(uint32 v);
    void writeBool(bool v);
    void writeChar(char v);

    // Raw bytes, no length prefix or terminator.
    void writeString(const std::string& s);

    // Raw bytes + '\n', round-trips with readString() (no-arg version).
    void writeLine(const std::string& s);

    void writeBytes(const void* src, size_t n);

private:
    void ensureCapacity(size_t neededTotal);

    uint8* mData;
    size_t mSize;     // logical length
    size_t mCapacity; // allocated length
    bool mOwns;
    size_t mPos;
};

} // namespace Aurora

#endif
