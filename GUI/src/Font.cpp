#include "Aurora/UI/Font.h"
#include "Aurora/UI/BitmapFont.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

Font::Font()
    : mSizePixels(16.0f)
{
}

bool Font::loadFromFile(const std::string& filename, float sizePixels)
{
    release();
    mBitmapFont.reset(new BitmapFont());
    if (mBitmapFont->loadFromFile(filename, sizePixels))
    {
        mSizePixels = sizePixels;
        return true;
    }
    mBitmapFont.reset();
    return false;
}

bool Font::loadFromMemory(const unsigned char* data, size_t dataSize, float sizePixels)
{
    release();
    mBitmapFont.reset(new BitmapFont());
    if (mBitmapFont->loadFromMemory(data, dataSize, sizePixels))
    {
        mSizePixels = sizePixels;
        return true;
    }
    mBitmapFont.reset();
    return false;
}

void Font::release()
{
    if (mBitmapFont)
    {
        mBitmapFont->release();
        mBitmapFont.reset();
    }
}

void Font::drawText(BatchRenderer* batch, const std::string& text,
                    int x, int y, int size, const Color& color) const
{
    if (!batch)
        return;

    if (mBitmapFont)
    {
        mBitmapFont->drawText(batch, text, x, y, color, size / mSizePixels);
    }
    else
    {
        drawFallbackText(batch, text, x, y, size, color);
    }
}

int Font::getTextWidth(BatchRenderer* batch, const std::string& text, int size) const
{
    if (!batch)
        return 0;

    if (mBitmapFont)
    {
        return mBitmapFont->getTextWidth(batch, text, size / mSizePixels);
    }
    else
    {
        return static_cast<int>(batch->TextWidth(static_cast<float>(size), text.c_str()));
    }
}

int Font::getLineHeight(int size) const
{
    if (mBitmapFont)
        return mBitmapFont->getLineHeight(size / mSizePixels);
    return size;
}

void Font::debugDrawAtlas(BatchRenderer* batch, int x, int y, int w, int h) const
{
    if (mBitmapFont)
        mBitmapFont->debugDrawAtlas(batch, x, y, w, h);
}

void Font::drawFallbackText(BatchRenderer* batch, const std::string& text,
                            int x, int y, int size, const Color& color) const
{
    batch->SetColor(color.r, color.g, color.b, color.a);
    batch->DrawText(static_cast<float>(x), static_cast<float>(y),
                    static_cast<float>(size), text.c_str());
}

} // namespace UI
} // namespace Aurora
