#pragma once

#include "Aurora/Math.h"
#include "Aurora/OpenGL.h"
#include "stb_truetype.h"
#include <string>
#include <vector>

namespace Aurora
{
class BatchRenderer;
class Texture;

namespace UI
{

// A Unicode codepoint range to pack into the font atlas.
struct FontRange
{
    int firstCodepoint;
    int numChars;
};

// TrueType-backed bitmap font using stb_truetype.
// Renders glyphs into an OpenGL texture atlas and draws via BatchRenderer.
// Supports UTF-8 text and multiple codepoint ranges (Latin, Latin-1, symbols, etc.).
class BitmapFont
{
public:
    BitmapFont();
    ~BitmapFont();

    // Load from a TTF file on disk with default ranges (ASCII + Latin-1 Supplement).
    bool loadFromFile(const std::string& filename, float sizePixels);

    // Load from a TTF file with custom codepoint ranges.
    bool loadFromFile(const std::string& filename, float sizePixels,
                       const std::vector<FontRange>& ranges);

    // Load from an in-memory TTF buffer (owns a copy of the data) with default ranges.
    bool loadFromMemory(const unsigned char* data, size_t dataSize, float sizePixels);

    // Load from memory with custom ranges.
    bool loadFromMemory(const unsigned char* data, size_t dataSize, float sizePixels,
                         const std::vector<FontRange>& ranges);

    // Release the atlas texture.
    void release();

    // Draw text at integer pixel coordinates. Supports UTF-8. 'scale' scales
    // the baked-atlas glyph quads at draw time (e.g. requestedSize/mSizePixels)
    // - there's only ever one atlas, baked at mSizePixels, so anything other
    // than 1.0 here is genuinely resized text, not a re-rasterization.
    void drawText(BatchRenderer* batch, const std::string& text,
                    int x, int y, const Color& color, float scale = 1.0f) const;

    // Measure text width in pixels, at the same 'scale' passed to drawText().
    // Supports UTF-8.
    int getTextWidth(BatchRenderer* batch, const std::string& text, float scale = 1.0f) const;
    int getLineHeight(float scale = 1.0f) const { return static_cast<int>(mSizePixels * 1.2f * scale); }
    int getAscent() const { return mAscent; }

    GLuint getAtlasHandle() const { return mAtlasHandle; }

    // Debug: draw the entire atlas texture to the screen.
    void debugDrawAtlas(BatchRenderer* batch, int x, int y, int w, int h) const;

private:
    bool buildAtlas(float sizePixels, const std::vector<FontRange>& ranges);
    int findRangeIndex(int codepoint) const;
    int charIndexForCodepoint(int codepoint) const;

    static bool decodeUTF8(const char*& text, int& codepoint);

    std::vector<unsigned char> mFontData;
    float mSizePixels;
    int mAscent;
    int mDescent;
    int mLineGap;

    GLuint mAtlasHandle;
    int mAtlasWidth;
    int mAtlasHeight;

    std::vector<FontRange> mRanges;
    std::vector<stbtt_packedchar> mPackedChars;
};

} // namespace UI
} // namespace Aurora
