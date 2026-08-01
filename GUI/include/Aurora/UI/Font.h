#pragma once

#include "Aurora/Math.h"
#include "Aurora/UI/BitmapFont.h"
#include <memory>
#include <string>

namespace Aurora
{
class BatchRenderer;

namespace UI
{


// Font wrapper for the UI subsystem.
// Can use either a TrueType-backed BitmapFont (stb_truetype) or fall back
// to the BatchRenderer's built-in 8x8 font.
class Font
{
public:
    Font();

    // Create from a TTF file. Returns true on success.
    bool loadFromFile(const std::string& filename, float sizePixels);

    // Create from an in-memory TTF buffer.
    bool loadFromMemory(const unsigned char* data, size_t dataSize, float sizePixels);

    // Release resources.
    void release();

    // Draw text at integer pixel coordinates.
    void drawText(BatchRenderer* batch, const std::string& text,
                  int x, int y, int size, const Color& color) const;

    // Returns pixel width for the given text and size.
    int getTextWidth(BatchRenderer* batch, const std::string& text, int size) const;

    // Line height for the current size.
    int getLineHeight(int size) const;

    // Debug: draw the atlas texture.
    void debugDrawAtlas(BatchRenderer* batch, int x, int y, int w, int h) const;

    bool isLoaded() const { return mBitmapFont != nullptr; }

private:
    void drawFallbackText(BatchRenderer* batch, const std::string& text,
                            int x, int y, int size, const Color& color) const;

    std::unique_ptr<BitmapFont> mBitmapFont;
    float mSizePixels;
};

} // namespace UI
} // namespace Aurora
