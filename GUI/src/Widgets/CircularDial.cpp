#include "Aurora/UI/Widgets/CircularDial.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"
#include <cmath>

namespace Aurora
{
namespace UI
{

namespace
{
const float kPi = 3.14159265358979f;
const float kPadding = 6.0f;
const int kArcSegments = 48;
}

CircularDial::CircularDial(Environment* env, Element* parent, int id, const IntRect& rect)
    : Element(env, parent, id, rect)
    , mMinValue(0.0f)
    , mMaxValue(100.0f)
    , mValue(0.0f)
    , mStartAngle(-135.0f)
    , mEndAngle(135.0f)
    , mStep(0.0f)
    , mDragging(false)
    , mStyle(DialStyle::Ticks)
    , mActiveColor(0, 0, 0, 0) // invalid sentinel: use skin default on first draw
    , mInactiveColor(0, 0, 0, 0)
    , mTickCount(40)
    , mShowValue(true)
    , mShowNeedle(true)
{
    setType(ElementType::CircularDial);
}

void CircularDial::setRange(float minValue, float maxValue)
{
    mMinValue = minValue;
    if (maxValue < minValue)
        maxValue = minValue;
    mMaxValue = maxValue;
    setValue(mValue);
}

void CircularDial::setAngleRange(float startAngle, float endAngle)
{
    mStartAngle = startAngle;
    mEndAngle = endAngle;
}

void CircularDial::setValue(float value)
{
    mValue = Clamp(snapToStep(value), mMinValue, mMaxValue);
}

float CircularDial::valueToFraction(float value) const
{
    if (mMaxValue <= mMinValue)
        return 0.0f;
    return Clamp((value - mMinValue) / (mMaxValue - mMinValue), 0.0f, 1.0f);
}

float CircularDial::valueToAngle(float value) const
{
    float frac = valueToFraction(value);
    return mStartAngle + frac * (mEndAngle - mStartAngle);
}

float CircularDial::angleToValue(float angle) const
{
    float range = mEndAngle - mStartAngle;
    if (std::fabs(range) < 0.0001f)
        return mMinValue;

    // Normalize the mouse angle into the same 360-degree window as the arc's
    // centre, so dragging past either end clamps to the nearest extreme instead
    // of wrapping around and jumping to the opposite end.
    float arcCenter = mStartAngle + range * 0.5f;
    float localAngle = angle;
    while (localAngle < arcCenter - 180.0f)
        localAngle += 360.0f;
    while (localAngle > arcCenter + 180.0f)
        localAngle -= 360.0f;

    float delta = localAngle - mStartAngle;
    if (range > 0.0f)
        delta = Clamp(delta, 0.0f, range);
    else
        delta = Clamp(delta, range, 0.0f);

    float frac = delta / range;
    return mMinValue + frac * (mMaxValue - mMinValue);
}

float CircularDial::snapToStep(float value) const
{
    if (mStep <= 0.0f)
        return value;
    // Steps are anchored at the range minimum, not at zero. Clamp happens
    // in setValue() after snapping because the nearest step can lie just
    // beyond a range endpoint (e.g. 0..10 with step 6).
    float steps = std::round((value - mMinValue) / mStep);
    return mMinValue + steps * mStep;
}

bool CircularDial::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::MousePressed:
        {
            if (isPointInside(event.mouseX, event.mouseY))
            {
                mEnvironment->setFocus(this);
                mDragging = true;
                float angle = atan2f(
                    static_cast<float>(event.mouseY - (rectTop(mAbsoluteRect) + mAbsoluteRect.height / 2)),
                    static_cast<float>(event.mouseX - (rectLeft(mAbsoluteRect) + mAbsoluteRect.width / 2)))
                    * 180.0f / kPi;
                float newValue = angleToValue(angle);
                if (newValue != mValue)
                {
                    setValue(newValue);
                    Event evt;
                    evt.type = EventType::CircularDialChanged;
                    evt.caller = this;
                    if (mParent)
                        mParent->onEvent(evt);
                }
            }
            return true;
        }

        case EventType::MouseMoved:
        {
            if (mDragging)
            {
                float angle = atan2f(
                    static_cast<float>(event.mouseY - (rectTop(mAbsoluteRect) + mAbsoluteRect.height / 2)),
                    static_cast<float>(event.mouseX - (rectLeft(mAbsoluteRect) + mAbsoluteRect.width / 2)))
                    * 180.0f / kPi;
                float newValue = angleToValue(angle);
                if (newValue != mValue)
                {
                    setValue(newValue);
                    Event evt;
                    evt.type = EventType::CircularDialChanged;
                    evt.caller = this;
                    if (mParent)
                        mParent->onEvent(evt);
                }
            }
            return true;
        }

        case EventType::MouseReleased:
        case EventType::ElementFocusLost:
            mDragging = false;
            return true;

        default:
            break;
    }

    return Element::onEvent(event);
}

void CircularDial::drawArcStyle(BatchRenderer* batch, int cx, int cy, int radius,
                                const Color& active, const Color& inactive, float frac) const
{
    (void)inactive;
    float currentAngle = mStartAngle + frac * (mEndAngle - mStartAngle);

    // Thin track background.
    batch->SetColor(inactive.r, inactive.g, inactive.b, inactive.a);
    batch->DrawArc(static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(radius - 2),
                   mStartAngle, mEndAngle, kArcSegments);

    // Active arc.
    batch->SetColor(active.r, active.g, active.b, active.a);
    if (mEndAngle > mStartAngle)
        batch->DrawArc(static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(radius - 2),
                       mStartAngle, currentAngle, kArcSegments);
    else
        batch->DrawArc(static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(radius - 2),
                       currentAngle, mStartAngle, kArcSegments);
}

void CircularDial::drawTicksStyle(BatchRenderer* batch, int cx, int cy, int radius,
                                  const Color& active, const Color& inactive, float frac) const
{
    float range = mEndAngle - mStartAngle;
    int ticks = Max(4, mTickCount);
    float tickAngleSpan = range / static_cast<float>(ticks - 1);

    const float innerR = static_cast<float>(radius - 10);
    const float outerR = static_cast<float>(radius - 2);
    const float midR = (innerR + outerR) * 0.5f;
    const float halfTickWidth = 2.0f; // line cap approx

    for (int i = 0; i < ticks; ++i)
    {
        float tickFrac = static_cast<float>(i) / static_cast<float>(ticks - 1);
        float angle = mStartAngle + tickFrac * range;
        float rad = angle * kPi / 180.0f;

        Color c = tickFrac <= frac ? active : inactive;
        batch->SetColor(c.r, c.g, c.b, c.a);

        // Draw each tick as a small radial rectangle (two triangles would be
        // better, but two thick lines work for this style).
        float cosA = cosf(rad);
        float sinA = sinf(rad);

        float x0 = static_cast<float>(cx) + cosA * innerR;
        float y0 = static_cast<float>(cy) + sinA * innerR;
        float x1 = static_cast<float>(cx) + cosA * outerR;
        float y1 = static_cast<float>(cy) + sinA * outerR;

        // Draw the tick line with a slight perpendicular offset for thickness.
        float tx = -sinA * halfTickWidth;
        float ty =  cosA * halfTickWidth;

        batch->DrawTriangle(x0 + tx, y0 + ty, x1 + tx, y1 + ty, x1 - tx, y1 - ty);
        batch->DrawTriangle(x0 + tx, y0 + ty, x1 - tx, y1 - ty, x0 - tx, y0 - ty);

        // Optional glowing cap at the outer end.
        if (tickFrac <= frac)
        {
            float capX = static_cast<float>(cx) + cosA * outerR;
            float capY = static_cast<float>(cy) + sinA * outerR;
            batch->DrawCircle(capX, capY, 2.0f, 8);
        }
    }

    // Value label in the center.
    if (mShowValue)
    {
        // Font is handled by the main draw() after the style is selected.
    }
}

void CircularDial::drawSegmentedRingStyle(BatchRenderer* batch, int cx, int cy, int radius,
                                          const Color& active, const Color& inactive, float frac) const
{
    float range = mEndAngle - mStartAngle;
    int segments = Max(4, mTickCount);
    float segmentSpan = range / static_cast<float>(segments);
    float gap = segmentSpan * 0.15f; // small gap between segments

    for (int i = 0; i < segments; ++i)
    {
        float segStart = mStartAngle + static_cast<float>(i) * segmentSpan + gap * 0.5f;
        float segEnd = segStart + segmentSpan - gap;
        float segMidFrac = (static_cast<float>(i) + 0.5f) / static_cast<float>(segments);
        bool activeSeg = segMidFrac <= frac;

        Color c = activeSeg ? active : inactive;
        batch->SetColor(c.r, c.g, c.b, c.a);
        batch->DrawArc(static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(radius - 4),
                       segStart, segEnd, Max(4, kArcSegments / segments));
    }
}

void CircularDial::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    int cx = rectLeft(mAbsoluteRect) + mAbsoluteRect.width / 2;
    int cy = rectTop(mAbsoluteRect) + mAbsoluteRect.height / 2;
    int radius = Max(16, Min(mAbsoluteRect.width, mAbsoluteRect.height) / 2 - static_cast<int>(kPadding));

    Color defaultActive = skin->getColor(DefaultColor::ActiveCaption);
    Color defaultInactive = skin->getColor(DefaultColor::Highlight);
    defaultInactive.a = 60;

    Color active = (mActiveColor.a == 0 && mActiveColor.r == 0 && mActiveColor.g == 0 && mActiveColor.b == 0)
                       ? defaultActive : mActiveColor;
    Color inactive = (mInactiveColor.a == 0 && mInactiveColor.r == 0 && mInactiveColor.g == 0 && mInactiveColor.b == 0)
                         ? defaultInactive : mInactiveColor;

    float frac = valueToFraction(mValue);
    float currentAngle = valueToAngle(mValue);

    switch (mStyle)
    {
        case DialStyle::Arc:
            drawArcStyle(batch, cx, cy, radius, active, inactive, frac);
            break;
        case DialStyle::Ticks:
            drawTicksStyle(batch, cx, cy, radius, active, inactive, frac);
            break;
        case DialStyle::SegmentedRing:
            drawSegmentedRingStyle(batch, cx, cy, radius, active, inactive, frac);
            break;
    }

    // Needle.
    if (mShowNeedle)
    {
        Color needleColor = skin->getColor(DefaultColor::ButtonText);
        float angleRad = currentAngle * kPi / 180.0f;
        float nx = static_cast<float>(cx) + cosf(angleRad) * static_cast<float>(radius - 8);
        float ny = static_cast<float>(cy) + sinf(angleRad) * static_cast<float>(radius - 8);
        batch->SetColor(needleColor.r, needleColor.g, needleColor.b, needleColor.a);
        batch->DrawThickLine(static_cast<float>(cx), static_cast<float>(cy), nx, ny, 2.0f);
      //  batch->DrawCircle(static_cast<float>(cx), static_cast<float>(cy), 5.0f, 12);
    }

    // Value label in the centre.
    Font* font = skin->getFont();
    if (font && mShowValue)
    {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.1f", mValue);
        int fontSize = 14;
        int textW = font->getTextWidth(batch, buf, fontSize);
        int textX = cx - textW / 2;
        int textY = cy - font->getLineHeight(fontSize) / 2;

        switch (mStyle)
        {
            case DialStyle::Arc:
                textY = cy - font->getLineHeight(fontSize) / 2-fontSize;
                break;
            case DialStyle::Ticks:
                textY = cy - font->getLineHeight(fontSize) / 2-fontSize;
                break;
            case DialStyle::SegmentedRing:
                textY = cy - font->getLineHeight(fontSize) / 2;
                break;
        }

        Color textColor = skin->getColor(DefaultColor::ButtonText);
        font->drawText(batch, buf, textX, textY, fontSize, textColor);
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
