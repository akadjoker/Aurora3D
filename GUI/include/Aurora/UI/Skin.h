#pragma once

#include "Aurora/Math.h"
#include "Aurora/UI/Font.h"

namespace Aurora
{
class BatchRenderer;

namespace UI
{

class Element;

enum class DefaultColor
{
    DarkShadow,
    Shadow,
    Face,
    HighLight,
    Light,
    ActiveBorder,
    ActiveCaption,
    ActiveCaptionText,
    AppWorkspace,
    ButtonText,
    GrayText,
    Highlight,
    HighlightText,
    InactiveBorder,
    InactiveCaption,
    Tooltip,
    TooltipBackground,
    ScrollBar,
    Window,
    WindowSymbol,
    Icon,
    IconHighlight,
    GrayWindowSymbol,
    Editable,
    GrayEditable,
    FocusedEditable,
    Count
};

enum class DefaultSize
{
    ScrollBarSize,
    MenuHeight,
    WindowButtonWidth,
    CheckBoxWidth,
    MessageBoxWidth,
    MessageBoxHeight,
    ButtonWidth,
    ButtonHeight,
    TextDistanceX,
    TextDistanceY,
    TitleBarTextDistanceX,
    TitleBarTextDistanceY,
    MessageBoxGapSpace,
    MessageBoxMinTextWidth,
    MessageBoxMaxTextWidth,
    MessageBoxMinTextHeight,
    MessageBoxMaxTextHeight,
    ButtonPressedImageOffsetX,
    ButtonPressedImageOffsetY,
    ButtonPressedTextOffsetX,
    ButtonPressedTextOffsetY,
    Count
};

enum class DefaultIcon
{
    WindowMaximize,
    WindowRestore,
    WindowClose,
    WindowMinimize,
    CursorUp,
    CursorDown,
    CursorLeft,
    CursorRight,
    MenuMore,
    CheckBoxChecked,
    DropDown,
    SmallCursorUp,
    SmallCursorDown,
    RadioButtonChecked,
    MoreLeft,
    MoreRight,
    MoreUp,
    MoreDown,
    WindowResize,
    Expand,
    Collapse,
    File,
    Directory,
    Count
};

enum class DefaultText
{
    MsgBoxOk,
    MsgBoxCancel,
    MsgBoxYes,
    MsgBoxNo,
    WindowClose,
    WindowRestore,
    WindowMinimize,
    WindowMaximize,
    Count
};

enum class SkinType
{
    Classic,
    Metallic,
    Burning,
    Dark, // Flat, VSCode Dark+ inspired palette.
};

class Skin
{
public:
    explicit Skin(SkinType type, BatchRenderer* batch);

    Color getColor(DefaultColor which) const;
    void setColor(DefaultColor which, const Color& color);

    int getSize(DefaultSize which) const;
    void setSize(DefaultSize which, int size);

    const char* getDefaultText(DefaultText which) const;
    void setDefaultText(DefaultText which, const char* text);

    Font* getFont() { return &mFont; }
    const Font* getFont() const { return &mFont; }

    // Load a new font from a TTF file. Returns true on success.
    bool loadFont(const std::string& filename, float sizePixels);

    void drawButtonPaneStandard(const IntRect& rect, const IntRect* clip = nullptr);
    void drawButtonPanePressed(const IntRect& rect, const IntRect* clip = nullptr);
    void drawSunkenPane(const Color& bgColor, bool flat, bool fillBackground,
                        const IntRect& rect, const IntRect* clip = nullptr);
    void drawWindowBackground(const Color& titleBarColor, bool drawTitleBar,
                              const IntRect& rect, const IntRect* clip = nullptr,
                              IntRect* checkClientArea = nullptr);
    void draw2DRectangle(const Color& color, const IntRect& rect, const IntRect* clip = nullptr);

private:
    void drawColoredRect(const Color& color, const IntRect& rect, const IntRect* clip);

    Color mColors[static_cast<int>(DefaultColor::Count)];
    int mSizes[static_cast<int>(DefaultSize::Count)];
    std::string mTexts[static_cast<int>(DefaultText::Count)];
    Font mFont;
    BatchRenderer* mBatch;
    SkinType mType;
    bool mUseGradient;
};

} // namespace UI
} // namespace Aurora
