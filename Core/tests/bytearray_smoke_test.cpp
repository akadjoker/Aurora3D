#include "Aurora/ByteArray.h"
#include <cstdio>
#include <cstring>

using namespace Aurora;

namespace
{

int gFailures = 0;

void check(bool cond, const char* what)
{
    if (cond) { std::printf("  ok   %s\n", what); return; }
    std::printf("  FAIL %s\n", what);
    ++gFailures;
}

// --- Reading a fixed, pre-filled buffer ---
void testReadBasics()
{
    std::printf("-- read basics --\n");

    uint8 raw[] = { 0x2A, 0x34, 0x12, 0x78, 0x56, 0x34, 0x12, 0x01, 0x41 };
    ByteArray ba(raw, sizeof(raw), /*takeOwnership=*/false);

    check(ba.readU8() == 0x2A, "readU8");
    check(ba.readU16() == 0x1234, "readU16 little-endian");
    check(ba.readU32() == 0x12345678, "readU32 little-endian");
    check(ba.readBool() == true, "readBool(1) == true");
    check(ba.readChar() == 'A', "readChar");
    check(ba.tell() == sizeof(raw), "tell() after reading every byte");
    check(!ba.canRead(1), "canRead(1) false at end of buffer");
}

void testReadPastEndIsSafe()
{
    std::printf("-- read past end --\n");

    uint8 raw[2] = { 0x01, 0x02 };
    ByteArray ba(raw, sizeof(raw), false);
    ba.seek(0);

    uint32 v = ba.readU32(); // only 2 bytes available for a 4-byte read
    check(v == 0, "readU32() past end returns 0 (zero-filled), not garbage");
    check(ba.tell() == ba.size(), "cursor clamped to size() after an over-read");
}

void testReadStringVariants()
{
    std::printf("-- read string variants --\n");

    // '\n'-terminated (Ogre .mesh convention)
    {
        uint8 raw[] = { 'h', 'i', '\n', 'X' };
        ByteArray ba(raw, sizeof(raw), false);
        std::string s = ba.readString();
        check(s == "hi", "readString() stops at newline");
        check(ba.tell() == 3, "readString() consumes the newline itself");
        check(ba.readChar() == 'X', "byte after the newline is still readable");
    }
    // fixed-length
    {
        uint8 raw[] = { 'a', 'b', 'c', 'd', 'e' };
        ByteArray ba(raw, sizeof(raw), false);
        std::string s = ba.readString(3);
        check(s == "abc", "readString(length) reads exactly that many bytes");
        check(ba.tell() == 3, "readString(length) advances the cursor by length");
    }
}

// --- Writing / growing ---
void testWriteGrowsOwnedBuffer()
{
    std::printf("-- write grows an owned buffer --\n");

    ByteArray ba; // default-constructed: empty, no allocation yet
    check(ba.size() == 0, "default-constructed ByteArray starts empty");

    ba.writeU8(0xAB);
    ba.writeU16(0x1234);
    ba.writeBool(true);
    ba.writeChar('Z');
    ba.writeString("hi");   // raw, no terminator
    ba.writeLine("line");   // + '\n'

    size_t expectedSize = 1 + 2 + 1 + 1 + 2 + 5;
    check(ba.size() == expectedSize, "size() grew to cover every write");
    check(ba.tell() == ba.size(), "write cursor ends at size() after sequential appends");

    ba.seek(0);
    check(ba.readU8() == 0xAB, "round-trip readU8() after write");
    check(ba.readU16() == 0x1234, "round-trip readU16() after write");
    check(ba.readBool() == true, "round-trip readBool() after write");
    check(ba.readChar() == 'Z', "round-trip readChar() after write");
    check(ba.readString(2) == "hi", "round-trip writeString()/readString(length)");
    check(ba.readString() == "line", "round-trip writeLine()/readString() (newline-terminated)");
}

void testWriteOverwritesInPlaceAfterSeek()
{
    std::printf("-- seek() then write patches bytes in place --\n");

    ByteArray ba;
    ba.writeU32(0x11111111);
    ba.writeU32(0x22222222);
    size_t sizeBefore = ba.size();

    ba.seek(0);
    ba.writeU32(0xDEADBEEF);

    check(ba.size() == sizeBefore, "overwriting existing bytes doesn't change size()");
    ba.seek(0);
    check(ba.readU32() == 0xDEADBEEF, "first u32 was overwritten");
    check(ba.readU32() == 0x22222222, "second u32 untouched by the earlier overwrite");
}

void testWriteFailsOnNonOwningViewPastCapacity()
{
    std::printf("-- write past capacity on a non-owning view is refused --\n");

    uint8 raw[4] = { 0, 0, 0, 0 };
    ByteArray ba(raw, sizeof(raw), /*takeOwnership=*/false);

    ba.writeU32(0xCAFEBABE); // exactly fills the 4-byte view - should succeed
    check(ba.size() == 4, "write that exactly fills a non-owning view succeeds");

    ba.writeU8(0xFF); // one more byte - view has no room and can't grow
    check(ba.size() == 4, "write past a non-owning view's capacity is a no-op, not a crash/realloc");
}

void testSeekOrigins()
{
    std::printf("-- seek(offset, origin) --\n");

    uint8 raw[10] = { 0,1,2,3,4,5,6,7,8,9 };
    ByteArray ba(raw, sizeof(raw), false);

    ba.seek(3, ByteArray::SeekBegin);
    check(ba.tell() == 3, "SeekBegin sets an absolute position");

    ba.seek(2, ByteArray::SeekCurrent);
    check(ba.tell() == 5, "SeekCurrent adds to the current position");

    ba.seek(-2, ByteArray::SeekCurrent);
    check(ba.tell() == 3, "SeekCurrent accepts a negative offset");

    ba.seek(0, ByteArray::SeekEnd);
    check(ba.tell() == ba.size(), "SeekEnd with offset 0 lands exactly at size()");

    ba.seek(-4, ByteArray::SeekEnd);
    check(ba.tell() == ba.size() - 4, "SeekEnd accepts a negative offset (seek backward from the end)");

    ba.seek(-100, ByteArray::SeekBegin);
    check(ba.tell() == 0, "seeking before byte 0 clamps to 0, doesn't underflow");
}

void testReserveAndClear()
{
    std::printf("-- reserve() / clear() --\n");

    ByteArray ba;
    ba.reserve(256);
    check(ba.size() == 0, "reserve() doesn't change size()");
    check(ba.tell() == 0, "reserve() doesn't move the cursor");

    ba.writeU32(0x01020304);
    ba.clear();
    check(ba.size() == 0, "clear() resets size() to 0");
    check(ba.tell() == 0, "clear() resets the cursor to 0");

    // The earlier reserve() should mean this write doesn't need to grow again;
    // functionally unobservable here beyond "it still works correctly".
    ba.writeU16(0xBEEF);
    ba.seek(0);
    check(ba.readU16() == 0xBEEF, "buffer still works correctly after clear() + reuse");
}

void testMoveSemantics()
{
    std::printf("-- move construction/assignment --\n");

    ByteArray a;
    a.writeU32(0x99887766);

    ByteArray b(std::move(a));
    check(b.size() == 4, "moved-to ByteArray inherits the source's size");
    b.seek(0);
    check(b.readU32() == 0x99887766, "moved-to ByteArray keeps the source's data");
    check(a.size() == 0, "moved-from ByteArray is left empty"); // NOLINT(bugprone-use-after-move)

    ByteArray c;
    c.writeU8(1);
    ByteArray d;
    d = std::move(c);
    check(d.size() == 1, "move-assigned ByteArray inherits the source's size");
}

} // namespace

int main()
{
    testReadBasics();
    testReadPastEndIsSafe();
    testReadStringVariants();
    testWriteGrowsOwnedBuffer();
    testWriteOverwritesInPlaceAfterSeek();
    testWriteFailsOnNonOwningViewPastCapacity();
    testSeekOrigins();
    testReserveAndClear();
    testMoveSemantics();

    if (gFailures == 0)
    {
        std::printf("\nByteArraySmokeTest: all checks passed\n");
        return 0;
    }
    std::printf("\nByteArraySmokeTest: %d check(s) failed\n", gFailures);
    return 1;
}
