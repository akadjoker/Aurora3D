#include "Aurora/UI/Skin.h"
#include "Aurora/UI/Types.h"
#include "Aurora/UI/Fonts/DefaultFont.h"
#include "Aurora/Batch.h"
#include "miniz.h"
#include <vector>

namespace Aurora
{
namespace UI
{

static bool loadEmbeddedDefaultFont(Font& font, float sizePixels)
{
    std::vector<unsigned char> uncompressed(gDefaultFontOriginalSize);
    mz_ulong uncompressedSize = gDefaultFontOriginalSize;
    mz_ulong compressedSize = gDefaultFontCompressedSize;

    int status = mz_uncompress(uncompressed.data(), &uncompressedSize,
                               gDefaultFontCompressed, compressedSize);
    if (status != MZ_OK)
    {
        printf("Skin: failed to decompress embedded font (mz_uncompress error %d)\n", status);
        return false;
    }

    if (uncompressedSize != gDefaultFontOriginalSize)
    {
        printf("Skin: embedded font decompressed size mismatch (%u != %u)\n",
               static_cast<unsigned int>(uncompressedSize), gDefaultFontOriginalSize);
        return false;
    }

    return font.loadFromMemory(uncompressed.data(), uncompressedSize, sizePixels);
}

Skin::Skin(SkinType type, BatchRenderer* batch)
    : mBatch(batch)
    , mType(type)
    , mUseGradient(false)
{
    // Load the small embedded default font (Karla-Regular). Fall back to system fonts if
    // decompression fails, and finally to the built-in 8x8 font.
    if (!loadEmbeddedDefaultFont(mFont, 24.0f))
    {
        if (!mFont.loadFromFile("/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf", 24.0f))
        {
            if (!mFont.loadFromFile("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 24.0f))
            {
                if (!mFont.loadFromFile("/usr/share/fonts/truetype/freefont/FreeSans.ttf", 24.0f))
                {
                    printf("Skin: could not load default TTF font, using BatchRenderer fallback font.\n");
                }
            }
        }
    }
    // Classic Windows-style default colors (R, G, B, A)
    mColors[static_cast<int>(DefaultColor::DarkShadow)]     = Color(64, 64, 64, 255);
    mColors[static_cast<int>(DefaultColor::Shadow)]       = Color(128, 128, 128, 255);
    mColors[static_cast<int>(DefaultColor::Face)]         = Color(192, 192, 192, 255);
    mColors[static_cast<int>(DefaultColor::HighLight)]    = Color(255, 255, 255, 255);
    mColors[static_cast<int>(DefaultColor::Light)]          = Color(224, 224, 224, 255);
    mColors[static_cast<int>(DefaultColor::ActiveBorder)] = Color(0, 0, 128, 255);
    mColors[static_cast<int>(DefaultColor::ActiveCaption)]  = Color(0, 0, 128, 255);
    mColors[static_cast<int>(DefaultColor::ActiveCaptionText)] = Color(255, 255, 255, 255);
    mColors[static_cast<int>(DefaultColor::AppWorkspace)] = Color(128, 128, 128, 255);
    mColors[static_cast<int>(DefaultColor::ButtonText)]   = Color(0, 0, 0, 255);
    mColors[static_cast<int>(DefaultColor::GrayText)]     = Color(128, 128, 128, 255);
    mColors[static_cast<int>(DefaultColor::Highlight)]    = Color(0, 0, 128, 255);
    mColors[static_cast<int>(DefaultColor::HighlightText)] = Color(255, 255, 255, 255);
    mColors[static_cast<int>(DefaultColor::InactiveBorder)] = Color(192, 192, 192, 255);
    mColors[static_cast<int>(DefaultColor::InactiveCaption)] = Color(192, 192, 192, 255);
    mColors[static_cast<int>(DefaultColor::Tooltip)]          = Color(0, 0, 0, 255);
    mColors[static_cast<int>(DefaultColor::TooltipBackground)] = Color(255, 255, 225, 255);
    mColors[static_cast<int>(DefaultColor::ScrollBar)]      = Color(192, 192, 192, 255);
    mColors[static_cast<int>(DefaultColor::Window)]         = Color(255, 255, 255, 255);
    mColors[static_cast<int>(DefaultColor::WindowSymbol)]  = Color(0, 0, 0, 255);
    mColors[static_cast<int>(DefaultColor::Icon)]           = Color(192, 192, 192, 255);
    mColors[static_cast<int>(DefaultColor::IconHighlight)] = Color(0, 0, 128, 255);
    mColors[static_cast<int>(DefaultColor::GrayWindowSymbol)] = Color(128, 128, 128, 255);
    mColors[static_cast<int>(DefaultColor::Editable)]       = Color(255, 255, 255, 255);
    mColors[static_cast<int>(DefaultColor::GrayEditable)]   = Color(192, 192, 192, 255);
    mColors[static_cast<int>(DefaultColor::FocusedEditable)] = Color(255, 255, 255, 255);

    if (type == SkinType::Dark)
    {
        // VSCode Dark+ inspired palette. Flat by design: DarkShadow/Shadow/
        // HighLight (the 3D bevel colors drawButtonPaneStandard/
        // drawSunkenPane/drawWindowBackground use for panel borders) are set
        // close to Face instead of a bright/dark contrast pair, so the
        // existing bevel-drawing code renders a thin flat border instead of
        // a chiseled 3D edge - no changes needed to Skin's draw* methods.
        mColors[static_cast<int>(DefaultColor::DarkShadow)]       = Color(24, 24, 24, 255);   // #181818
        mColors[static_cast<int>(DefaultColor::Shadow)]           = Color(60, 60, 60, 255);   // #3c3c3c
        mColors[static_cast<int>(DefaultColor::Face)]             = Color(37, 37, 38, 255);   // #252526
        mColors[static_cast<int>(DefaultColor::HighLight)]        = Color(60, 60, 60, 255);   // #3c3c3c
        mColors[static_cast<int>(DefaultColor::Light)]            = Color(45, 45, 45, 255);   // #2d2d2d
        mColors[static_cast<int>(DefaultColor::ActiveBorder)]     = Color(0, 122, 204, 255);  // #007acc accent
        mColors[static_cast<int>(DefaultColor::ActiveCaption)]    = Color(51, 51, 51, 255);   // #333333
        mColors[static_cast<int>(DefaultColor::ActiveCaptionText)] = Color(255, 255, 255, 255);
        mColors[static_cast<int>(DefaultColor::AppWorkspace)]     = Color(30, 30, 30, 255);   // #1e1e1e
        mColors[static_cast<int>(DefaultColor::ButtonText)]       = Color(204, 204, 204, 255); // #cccccc
        mColors[static_cast<int>(DefaultColor::GrayText)]         = Color(133, 133, 133, 255); // #858585
        mColors[static_cast<int>(DefaultColor::Highlight)]        = Color(9, 71, 113, 255);   // #094771 selection
        mColors[static_cast<int>(DefaultColor::HighlightText)]    = Color(255, 255, 255, 255);
        mColors[static_cast<int>(DefaultColor::InactiveBorder)]   = Color(60, 60, 60, 255);
        mColors[static_cast<int>(DefaultColor::InactiveCaption)]  = Color(45, 45, 45, 255);
        mColors[static_cast<int>(DefaultColor::Tooltip)]          = Color(204, 204, 204, 255);
        mColors[static_cast<int>(DefaultColor::TooltipBackground)] = Color(37, 37, 38, 255);
        mColors[static_cast<int>(DefaultColor::ScrollBar)]        = Color(30, 30, 30, 255);
        mColors[static_cast<int>(DefaultColor::Window)]           = Color(30, 30, 30, 255);   // #1e1e1e
        mColors[static_cast<int>(DefaultColor::WindowSymbol)]     = Color(204, 204, 204, 255);
        mColors[static_cast<int>(DefaultColor::Icon)]             = Color(204, 204, 204, 255);
        mColors[static_cast<int>(DefaultColor::IconHighlight)]    = Color(0, 122, 204, 255);
        mColors[static_cast<int>(DefaultColor::GrayWindowSymbol)] = Color(133, 133, 133, 255);
        mColors[static_cast<int>(DefaultColor::Editable)]         = Color(60, 60, 60, 255);   // #3c3c3c input bg
        mColors[static_cast<int>(DefaultColor::GrayEditable)]     = Color(45, 45, 45, 255);
        mColors[static_cast<int>(DefaultColor::FocusedEditable)]  = Color(60, 60, 60, 255);
    }

    mSizes[static_cast<int>(DefaultSize::ScrollBarSize)] = 14;
    mSizes[static_cast<int>(DefaultSize::MenuHeight)] = 30;
    mSizes[static_cast<int>(DefaultSize::WindowButtonWidth)] = 15;
    mSizes[static_cast<int>(DefaultSize::CheckBoxWidth)] = 18;
    mSizes[static_cast<int>(DefaultSize::MessageBoxWidth)] = 500;
    mSizes[static_cast<int>(DefaultSize::MessageBoxHeight)] = 200;
    mSizes[static_cast<int>(DefaultSize::ButtonWidth)] = 80;
    mSizes[static_cast<int>(DefaultSize::ButtonHeight)] = 30;
    mSizes[static_cast<int>(DefaultSize::TextDistanceX)] = 2;
    mSizes[static_cast<int>(DefaultSize::TextDistanceY)] = 0;
    mSizes[static_cast<int>(DefaultSize::TitleBarTextDistanceX)] = 2;
    mSizes[static_cast<int>(DefaultSize::TitleBarTextDistanceY)] = 0;
    mSizes[static_cast<int>(DefaultSize::MessageBoxGapSpace)] = 15;
    mSizes[static_cast<int>(DefaultSize::MessageBoxMinTextWidth)] = 0;
    mSizes[static_cast<int>(DefaultSize::MessageBoxMaxTextWidth)] = 500;
    mSizes[static_cast<int>(DefaultSize::MessageBoxMinTextHeight)] = 0;
    mSizes[static_cast<int>(DefaultSize::MessageBoxMaxTextHeight)] = 99999;
    mSizes[static_cast<int>(DefaultSize::ButtonPressedImageOffsetX)] = 1;
    mSizes[static_cast<int>(DefaultSize::ButtonPressedImageOffsetY)] = 1;
    mSizes[static_cast<int>(DefaultSize::ButtonPressedTextOffsetX)] = 0;
    mSizes[static_cast<int>(DefaultSize::ButtonPressedTextOffsetY)] = 2;

    mTexts[static_cast<int>(DefaultText::MsgBoxOk)]     = "OK";
    mTexts[static_cast<int>(DefaultText::MsgBoxCancel)] = "Cancel";
    mTexts[static_cast<int>(DefaultText::MsgBoxYes)]    = "Yes";
    mTexts[static_cast<int>(DefaultText::MsgBoxNo)]     = "No";
    mTexts[static_cast<int>(DefaultText::WindowClose)]      = "Close";
    mTexts[static_cast<int>(DefaultText::WindowRestore)]     = "Restore";
    mTexts[static_cast<int>(DefaultText::WindowMinimize)]  = "Minimize";
    mTexts[static_cast<int>(DefaultText::WindowMaximize)]   = "Maximize";

    mUseGradient = (type == SkinType::Metallic || type == SkinType::Burning);
    (void)mUseGradient; // gradient not implemented yet
}

Color Skin::getColor(DefaultColor which) const
{
    int idx = static_cast<int>(which);
    if (idx >= 0 && idx < static_cast<int>(DefaultColor::Count))
        return mColors[idx];
    return Color(255, 255, 255, 255);
}

void Skin::setColor(DefaultColor which, const Color& color)
{
    int idx = static_cast<int>(which);
    if (idx >= 0 && idx < static_cast<int>(DefaultColor::Count))
        mColors[idx] = color;
}

int Skin::getSize(DefaultSize which) const
{
    int idx = static_cast<int>(which);
    if (idx >= 0 && idx < static_cast<int>(DefaultSize::Count))
        return mSizes[idx];
    return 0;
}

void Skin::setSize(DefaultSize which, int size)
{
    int idx = static_cast<int>(which);
    if (idx >= 0 && idx < static_cast<int>(DefaultSize::Count))
        mSizes[idx] = size;
}

const char* Skin::getDefaultText(DefaultText which) const
{
    int idx = static_cast<int>(which);
    if (idx >= 0 && idx < static_cast<int>(DefaultText::Count))
        return mTexts[idx].c_str();
    return "";
}

void Skin::setDefaultText(DefaultText which, const char* text)
{
    int idx = static_cast<int>(which);
    if (idx >= 0 && idx < static_cast<int>(DefaultText::Count))
        mTexts[idx] = text ? text : "";
}

bool Skin::loadFont(const std::string& filename, float sizePixels)
{
    return mFont.loadFromFile(filename, sizePixels);
}

void Skin::drawColoredRect(const Color& color, const IntRect& rect, const IntRect* clip)
{
    if (!mBatch || isRectEmpty(rect))
        return;

    IntRect drawRect = rect;
    if (clip && !clipRects(rect, *clip, drawRect))
        return;

    mBatch->SetColor(color.r, color.g, color.b, color.a);
    mBatch->DrawRect(static_cast<float>(rectLeft(drawRect)),
                     static_cast<float>(rectTop(drawRect)),
                     static_cast<float>(rectWidth(drawRect)),
                     static_cast<float>(rectHeight(drawRect)),
                     true);
}

void Skin::draw2DRectangle(const Color& color, const IntRect& rect, const IntRect* clip)
{
    drawColoredRect(color, rect, clip);
}

void Skin::drawButtonPaneStandard(const IntRect& r, const IntRect* clip)
{
    IntRect rect = r;

    // Outer dark shadow
    drawColoredRect(getColor(DefaultColor::DarkShadow), rect, clip);

    // Highlight
    rect.width -= 1;
    rect.height -= 1;
    drawColoredRect(getColor(DefaultColor::HighLight), rect, clip);

    // Shadow
    rect.x += 1;
    rect.y += 1;
    drawColoredRect(getColor(DefaultColor::Shadow), rect, clip);

    // Face
    rect.width -= 1;
    rect.height -= 1;
    drawColoredRect(getColor(DefaultColor::Face), rect, clip);
}

void Skin::drawButtonPanePressed(const IntRect& r, const IntRect* clip)
{
    IntRect rect = r;

    // Outer highlight
    drawColoredRect(getColor(DefaultColor::HighLight), rect, clip);

    // Dark shadow
    rect.width -= 1;
    rect.height -= 1;
    drawColoredRect(getColor(DefaultColor::DarkShadow), rect, clip);

    // Shadow
    rect.x += 1;
    rect.y += 1;
    drawColoredRect(getColor(DefaultColor::Shadow), rect, clip);

    // Face
    rect.x += 1;
    rect.y += 1;
    drawColoredRect(getColor(DefaultColor::Face), rect, clip);
}

void Skin::drawSunkenPane(const Color& bgColor, bool flat, bool fillBackground,
                          const IntRect& r, const IntRect* clip)
{
    IntRect rect = r;

    if (fillBackground)
        drawColoredRect(bgColor, rect, clip);

    if (flat)
    {
        // Top
        rect.height = 1;
        drawColoredRect(getColor(DefaultColor::Shadow), rect, clip);

        // Left
        rect = r;
        rect.y += 1;
        rect.width = 1;
        drawColoredRect(getColor(DefaultColor::Shadow), rect, clip);

        // Right
        rect = r;
        rect.x = rectRight(r) - 1;
        rect.width = 1;
        drawColoredRect(getColor(DefaultColor::HighLight), rect, clip);

        // Bottom
        rect = r;
        rect.y = rectBottom(r) - 1;
        rect.height = 1;
        rect.x += 1;
        rect.width -= 1;
        drawColoredRect(getColor(DefaultColor::HighLight), rect, clip);
    }
    else
    {
        // Deep sunken pane
        // Top
        rect.height = 1;
        drawColoredRect(getColor(DefaultColor::Shadow), rect, clip);
        // Left
        rect = r;
        rect.y += 1;
        rect.width = 1;
        drawColoredRect(getColor(DefaultColor::Shadow), rect, clip);
        // Right
        rect = r;
        rect.x = rectRight(r) - 1;
        rect.width = 1;
        drawColoredRect(getColor(DefaultColor::HighLight), rect, clip);
        // Bottom
        rect = r;
        rect.y = rectBottom(r) - 1;
        rect.height = 1;
        rect.x += 1;
        rect.width -= 1;
        drawColoredRect(getColor(DefaultColor::HighLight), rect, clip);
    }
}

void Skin::drawWindowBackground(const Color& titleBarColor, bool drawTitleBar,
                                const IntRect& r, const IntRect* clip,
                                IntRect* checkClientArea)
{
    IntRect rect = r;

    // Top border
    rect.height = 1;
    if (!checkClientArea)
        drawColoredRect(getColor(DefaultColor::HighLight), rect, clip);

    // Left border
    rect = r;
    rect.width = 1;
    if (!checkClientArea)
        drawColoredRect(getColor(DefaultColor::HighLight), rect, clip);

    // Right border outer
    rect = r;
    rect.x = rectRight(r) - 1;
    rect.width = 1;
    if (!checkClientArea)
        drawColoredRect(getColor(DefaultColor::DarkShadow), rect, clip);

    // Right border inner
    rect.x -= 1;
    rect.y += 1;
    rect.height -= 2;
    rect.width = 1;
    if (!checkClientArea)
        drawColoredRect(getColor(DefaultColor::Shadow), rect, clip);

    // Bottom border outer
    rect = r;
    rect.y = rectBottom(r) - 1;
    rect.height = 1;
    if (!checkClientArea)
        drawColoredRect(getColor(DefaultColor::DarkShadow), rect, clip);

    // Bottom border inner
    rect.x += 1;
    rect.y -= 1;
    rect.width -= 2;
    rect.height = 1;
    if (!checkClientArea)
        drawColoredRect(getColor(DefaultColor::Shadow), rect, clip);

    // Client area
    IntRect client;
    client.x = r.x + 1;
    client.y = r.y + 1;
    client.width = r.width - 3;
    client.height = r.height - 3;

    if (checkClientArea)
    {
        *checkClientArea = client;
    }
    else
    {
        drawColoredRect(getColor(DefaultColor::Face), client, clip);
    }

    if (drawTitleBar)
    {
        IntRect titleBar;
        titleBar.x = r.x + 2;
        titleBar.y = r.y + 2;
        titleBar.width = r.width - 4;
        titleBar.height = getSize(DefaultSize::WindowButtonWidth) + 2;

        if (checkClientArea)
        {
            checkClientArea->y = rectBottom(titleBar);
            checkClientArea->height -= titleBar.height;
        }
        else
        {
            drawColoredRect(titleBarColor, titleBar, clip);
        }
    }
}

} // namespace UI
} // namespace Aurora
