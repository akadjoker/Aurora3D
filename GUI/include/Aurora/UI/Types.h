#pragma once

#include "Aurora/Math.h"

namespace Aurora
{
namespace UI
{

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
