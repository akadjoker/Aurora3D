#define STB_TRUETYPE_IMPLEMENTATION
#include "Aurora/UI/BitmapFont.h"
#include "Aurora/Batch.h"
#include <cstdio>
#include <cstring>

namespace Aurora
{
namespace UI
{

// Default ranges: a practical set for Western UI text and common symbols.
// Uses a small embedded font (Karla-Regular). Adjust ranges if you load a larger font.
static std::vector<FontRange> getDefaultRanges()
{
    std::vector<FontRange> ranges;
    ranges.push_back({0x0020, 96});   // Basic Latin (space..~)
    ranges.push_back({0x00A0, 96});   // Latin-1 Supplement (accents, ç, ã, €, etc.)
    ranges.push_back({0x2000, 64});   // General Punctuation (quotes, dashes, bullets)
    ranges.push_back({0x2190, 112});  // Arrows
    ranges.push_back({0x25A0, 96});   // Geometric Shapes (squares, triangles, stars)
    return ranges;
}

BitmapFont::BitmapFont()
    : mSizePixels(16.0f)
    , mAscent(0)
    , mDescent(0)
    , mLineGap(0)
    , mAtlasHandle(0)
    , mAtlasWidth(1024)
    , mAtlasHeight(1024)
{
}

BitmapFont::~BitmapFont()
{
    release();
}

bool BitmapFont::loadFromFile(const std::string& filename, float sizePixels)
{
    return loadFromFile(filename, sizePixels, getDefaultRanges());
}

bool BitmapFont::loadFromFile(const std::string& filename, float sizePixels,
                                const std::vector<FontRange>& ranges)
{
    FILE* f = fopen(filename.c_str(), "rb");
    if (!f)
    {
        printf("BitmapFont: failed to open '%s'\n", filename.c_str());
        return false;
    }

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (size <= 0)
    {
        fclose(f);
        return false;
    }

    mFontData.resize(static_cast<size_t>(size));
    if (fread(mFontData.data(), 1, static_cast<size_t>(size), f) != static_cast<size_t>(size))
    {
        fclose(f);
        mFontData.clear();
        return false;
    }
    fclose(f);

    return buildAtlas(sizePixels, ranges);
}

bool BitmapFont::loadFromMemory(const unsigned char* data, size_t dataSize, float sizePixels)
{
    return loadFromMemory(data, dataSize, sizePixels, getDefaultRanges());
}

bool BitmapFont::loadFromMemory(const unsigned char* data, size_t dataSize, float sizePixels,
                                 const std::vector<FontRange>& ranges)
{
    if (!data || dataSize == 0)
        return false;

    mFontData.resize(dataSize);
    memcpy(mFontData.data(), data, dataSize);

    return buildAtlas(sizePixels, ranges);
}

bool BitmapFont::buildAtlas(float sizePixels, const std::vector<FontRange>& ranges)
{
    if (mFontData.empty())
        return false;

    release();

    mRanges = ranges;
    mSizePixels = sizePixels;

    stbtt_fontinfo font;
    if (!stbtt_InitFont(&font, mFontData.data(), stbtt_GetFontOffsetForIndex(mFontData.data(), 0)))
    {
        printf("BitmapFont: stbtt_InitFont failed\n");
        return false;
    }

    int ascent, descent, lineGap;
    stbtt_GetFontVMetrics(&font, &ascent, &descent, &lineGap);
    float scale = stbtt_ScaleForPixelHeight(&font, sizePixels);
    mAscent = static_cast<int>(ascent * scale);
    mDescent = static_cast<int>(descent * scale);
    mLineGap = static_cast<int>(lineGap * scale);

    // Compute total glyph count and build stbtt_pack_range array.
    int totalGlyphs = 0;
    for (size_t i = 0; i < ranges.size(); ++i)
        totalGlyphs += ranges[i].numChars;

    if (totalGlyphs <= 0)
    {
        printf("BitmapFont: no ranges specified\n");
        return false;
    }

    mPackedChars.resize(totalGlyphs);

    std::vector<stbtt_pack_range> packRanges;
    packRanges.resize(ranges.size());
    int charIndex = 0;
    for (size_t i = 0; i < ranges.size(); ++i)
    {
        packRanges[i].font_size = sizePixels;
        packRanges[i].first_unicode_codepoint_in_range = ranges[i].firstCodepoint;
        packRanges[i].num_chars = ranges[i].numChars;
        packRanges[i].chardata_for_range = &mPackedChars[charIndex];
        packRanges[i].h_oversample = 2;
        packRanges[i].v_oversample = 2;
        charIndex += ranges[i].numChars;
    }

    // Try to pack into a 1024x1024 atlas; if it fails, grow to 2048.
    std::vector<unsigned char> bitmap;
    bitmap.resize(mAtlasWidth * mAtlasHeight);

    stbtt_pack_context pc;
    if (!stbtt_PackBegin(&pc, bitmap.data(), mAtlasWidth, mAtlasHeight, 0, 1, nullptr))
    {
        printf("BitmapFont: stbtt_PackBegin failed\n");
        return false;
    }

    if (!stbtt_PackFontRanges(&pc, mFontData.data(), 0, packRanges.data(),
                               static_cast<int>(packRanges.size())))
    {
        stbtt_PackEnd(&pc);

        // Retry with 4096x4096 atlas
        mAtlasWidth = 4096;
        mAtlasHeight = 4096;
        bitmap.resize(mAtlasWidth * mAtlasHeight);

        if (!stbtt_PackBegin(&pc, bitmap.data(), mAtlasWidth, mAtlasHeight, 0, 1, nullptr))
        {
            printf("BitmapFont: stbtt_PackBegin failed (4096)\n");
            return false;
        }

        if (!stbtt_PackFontRanges(&pc, mFontData.data(), 0, packRanges.data(),
                                   static_cast<int>(packRanges.size())))
        {
            stbtt_PackEnd(&pc);
            printf("BitmapFont: stbtt_PackFontRanges failed even at 4096x4096\n");
            return false;
        }
    }

    stbtt_PackEnd(&pc);

    // Convert alpha-only atlas to RGBA for simpler blending with the BatchRenderer shader.
    std::vector<unsigned char> rgba;
    rgba.resize(mAtlasWidth * mAtlasHeight * 4);
    for (int i = 0; i < mAtlasWidth * mAtlasHeight; ++i)
    {
        unsigned char a = bitmap[i];
        rgba[i * 4 + 0] = 255;
        rgba[i * 4 + 1] = 255;
        rgba[i * 4 + 2] = 255;
        rgba[i * 4 + 3] = a;
    }

    glGenTextures(1, &mAtlasHandle);
    glBindTexture(GL_TEXTURE_2D, mAtlasHandle);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, mAtlasWidth, mAtlasHeight, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    printf("BitmapFont: built atlas %dx%d for size %.0f with %zu ranges, %d glyphs (handle=%u)\n",
           mAtlasWidth, mAtlasHeight, sizePixels, ranges.size(), totalGlyphs, mAtlasHandle);

    return true;
}

void BitmapFont::release()
{
    if (mAtlasHandle)
    {
        glDeleteTextures(1, &mAtlasHandle);
        mAtlasHandle = 0;
    }
}

int BitmapFont::findRangeIndex(int codepoint) const
{
    int index = 0;
    for (size_t i = 0; i < mRanges.size(); ++i)
    {
        if (codepoint >= mRanges[i].firstCodepoint &&
            codepoint < mRanges[i].firstCodepoint + mRanges[i].numChars)
        {
            return index;
        }
        index += mRanges[i].numChars;
    }
    return -1;
}

int BitmapFont::charIndexForCodepoint(int codepoint) const
{
    int index = 0;
    for (size_t i = 0; i < mRanges.size(); ++i)
    {
        if (codepoint >= mRanges[i].firstCodepoint &&
            codepoint < mRanges[i].firstCodepoint + mRanges[i].numChars)
        {
            return index + (codepoint - mRanges[i].firstCodepoint);
        }
        index += mRanges[i].numChars;
    }
    return -1;
}

bool BitmapFont::decodeUTF8(const char*& text, int& codepoint)
{
    const unsigned char* s = reinterpret_cast<const unsigned char*>(text);

    if (s[0] == 0)
        return false;

    if (s[0] < 0x80)
    {
        codepoint = s[0];
        text += 1;
        return true;
    }

    if ((s[0] & 0xE0) == 0xC0)
    {
        if ((s[1] & 0xC0) != 0x80) return false;
        codepoint = ((s[0] & 0x1F) << 6) | (s[1] & 0x3F);
        text += 2;
        return true;
    }

    if ((s[0] & 0xF0) == 0xE0)
    {
        if ((s[1] & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80) return false;
        codepoint = ((s[0] & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F);
        text += 3;
        return true;
    }

    if ((s[0] & 0xF8) == 0xF0)
    {
        if ((s[1] & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80 || (s[3] & 0xC0) != 0x80)
            return false;
        codepoint = ((s[0] & 0x07) << 18) | ((s[1] & 0x3F) << 12) |
                    ((s[2] & 0x3F) << 6) | (s[3] & 0x3F);
        text += 4;
        return true;
    }

    // Invalid leading byte; skip it.
    codepoint = s[0];
    text += 1;
    return true;
}

void BitmapFont::drawText(BatchRenderer* batch, const std::string& text,
                          int x, int y, const Color& color) const
{
    if (!batch || !mAtlasHandle || text.empty())
        return;

    batch->SetColor((unsigned char)color.r, (unsigned char)color.g,
                    (unsigned char)color.b, (unsigned char)color.a);

    float posX = static_cast<float>(x);
    float posY = static_cast<float>(y + mAscent); // baseline

    const char* c = text.c_str();
    int codepoint;
    while (decodeUTF8(c, codepoint))
    {
        if (codepoint == '\n')
        {
            posX = static_cast<float>(x);
            posY += getLineHeight();
            continue;
        }

        int idx = charIndexForCodepoint(codepoint);
        if (idx < 0)
        {
            // Unsupported codepoint: draw a replacement box or skip.
            idx = charIndexForCodepoint('?');
            if (idx < 0)
            {
                // Try to advance using a fallback width.
                posX += mSizePixels * 0.5f;
                continue;
            }
        }

        stbtt_aligned_quad q;
        stbtt_GetPackedQuad(&mPackedChars[idx], mAtlasWidth, mAtlasHeight,
                            0, &posX, &posY, &q, 1);

        // Skip whitespace (zero-size quads)
        if (q.x0 == q.x1 || q.y0 == q.y1)
            continue;

        batch->SetTextureId(mAtlasHandle);
        batch->Begin(0x0007); // MODE_QUADS

        batch->SetTexcoord(q.s0, q.t0);
        batch->Vertex3(q.x0, q.y0, 0.0f);

        batch->SetTexcoord(q.s1, q.t0);
        batch->Vertex3(q.x1, q.y0, 0.0f);

        batch->SetTexcoord(q.s1, q.t1);
        batch->Vertex3(q.x1, q.y1, 0.0f);

        batch->SetTexcoord(q.s0, q.t1);
        batch->Vertex3(q.x0, q.y1, 0.0f);

        batch->End();
    }
}

int BitmapFont::getTextWidth(BatchRenderer* batch, const std::string& text) const
{
    (void)batch;
    if (mPackedChars.empty())
        return 0;

    float width = 0.0f;
    float lineWidth = 0.0f;
    float maxLineWidth = 0.0f;

    const char* c = text.c_str();
    int codepoint;
    while (decodeUTF8(c, codepoint))
    {
        if (codepoint == '\n')
        {
            maxLineWidth = Max(maxLineWidth, lineWidth);
            lineWidth = 0.0f;
            continue;
        }

        int idx = charIndexForCodepoint(codepoint);
        if (idx < 0)
        {
            lineWidth += mSizePixels * 0.5f;
            continue;
        }

        lineWidth += mPackedChars[idx].xadvance;
    }

    maxLineWidth = Max(maxLineWidth, lineWidth);
    return static_cast<int>(maxLineWidth);
}

void BitmapFont::debugDrawAtlas(BatchRenderer* batch, int x, int y, int w, int h) const
{
    if (!batch || !mAtlasHandle)
        return;

    batch->SetTextureId(mAtlasHandle);
    batch->SetColor((unsigned char)255, (unsigned char)255,
                    (unsigned char)255, (unsigned char)255);
    batch->DrawTexture(mAtlasHandle, static_cast<float>(x), static_cast<float>(y),
                       static_cast<float>(w), static_cast<float>(h));
}

} // namespace UI
} // namespace Aurora
