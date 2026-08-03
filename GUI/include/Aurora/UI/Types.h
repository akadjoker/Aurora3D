#pragma once

#include "Aurora/Math.h"

namespace Aurora
{
namespace UI
{

class Element;

// Font size most widgets draw their own text at (labels, buttons, list
// rows, title bars, ...) - one shared constant instead of each widget
// hardcoding its own "16", now that Font/BitmapFont genuinely scale by the
// requested size (see BitmapFont::drawText()'s 'scale' param) instead of
// silently ignoring it and always drawing at the loaded TTF atlas's own
// baked size, whatever that happens to be.
const int kDefaultFontSize = 16;

// Repositions 'container's existing children into a single row (horizontal)
// or column (vertical), in their current order, 'gap' pixels apart with
// 'padding' pixels of margin on every side - each child keeps its own
// size along the stacking axis (height for a row, width for a column) but
// is stretched to fill the cross axis. The "one widget per row/column,
// full cross-size, top-to-bottom or left-to-right" layout every simple
// container widget here needs (SidePanel's content area, StatusBar's
// content area, ...) - not a full flex/grid system, just this one shared
// case. Call again after adding/removing a child.
void stackVertically(Element* container, int padding = 8, int gap = 6);
void stackHorizontally(Element* container, int padding = 8, int gap = 6);

// Horizontal text alignment, e.g. for StaticText/ComboBox - same knob as
// Irrlicht's IGUIStaticText::setTextAlignment()/IGUIComboBox's HAlign, just
// horizontal-only since nothing here needs vertical alignment configurable
// (every widget already vertically centers its single line, matching
// Irrlicht's own default there).
enum class TextAlign
{
    Left,
    Center,
    Right,
};

inline int alignTextX(int rectX, int rectWidth, int textWidth, TextAlign align)
{
    switch (align)
    {
        case TextAlign::Center: return rectX + (rectWidth - textWidth) / 2;
        case TextAlign::Right:  return rectX + rectWidth - textWidth;
        case TextAlign::Left:
        default:                return rectX;
    }
}

inline int rectLeft(const IntRect& r) { return r.x; }
inline int rectRight(const IntRect& r) { return r.x + r.width; }
inline int rectTop(const IntRect& r) { return r.y; }
inline int rectBottom(const IntRect& r) { return r.y + r.height; }
inline int rectWidth(const IntRect& r) { return r.width; }
inline int rectHeight(const IntRect& r) { return r.height; }

inline bool isPointInside(const IntRect& r, int x, int y)
{
    return x >= rectLeft(r) && x < rectRight(r) &&
           y >= rectTop(r) && y < rectBottom(r);
}

inline bool isPointInside(const IntRect& r, const Vec2i& p)
{
    return isPointInside(r, p.x, p.y);
}

inline bool isRectEmpty(const IntRect& r)
{
    return r.width <= 0 || r.height <= 0;
}

// Clips 'subject' against 'clip', writing result into 'out'. Returns false if empty.
inline bool clipRects(const IntRect& subject, const IntRect& clip, IntRect& out)
{
    int left = Max(rectLeft(subject), rectLeft(clip));
    int top = Max(rectTop(subject), rectTop(clip));
    int right = Min(rectRight(subject), rectRight(clip));
    int bottom = Min(rectBottom(subject), rectBottom(clip));

    if (right <= left || bottom <= top)
    {
        out = IntRect(0, 0, 0, 0);
        return false;
    }

    out.x = left;
    out.y = top;
    out.width = right - left;
    out.height = bottom - top;
    return true;
}

inline void setRect(IntRect& r, int x, int y, int w, int h)
{
    r.x = x;
    r.y = y;
    r.width = w;
    r.height = h;
}

inline void setRectFromPoints(IntRect& r, int x1, int y1, int x2, int y2)
{
    r.x = x1;
    r.y = y1;
    r.width = x2 - x1;
    r.height = y2 - y1;
}

// Monotonic wall-clock time in milliseconds, for double-click timing and
// blink cursors. Declared here, implemented in Types.cpp — keeps the
// platform header (windows.h/time.h) out of this widely-included file.
// Deliberately not clock(): that's CPU time, which barely advances while
// the render loop is blocked on vsync, so it doesn't track real elapsed time.
double nowMs();

} // namespace UI
} // namespace Aurora
