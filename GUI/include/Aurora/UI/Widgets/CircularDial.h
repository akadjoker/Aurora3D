#pragma once

#include "Aurora/UI/Element.h"
#include "Aurora/Math.h"

namespace Aurora
{
namespace UI
{

enum class DialStyle
{
    Arc,          // smooth arc (default)
    Ticks,        // individual radial ticks coloured by current value
    SegmentedRing // thick filled arc segments, like a progress ring
};

// A circular knob/dial widget for picking a value in a range. Useful for
// angles, percentages, or any scalar where a circular gesture feels natural.
// The value maps linearly from startAngle to endAngle (in degrees, 0 = right,
// positive clockwise, matching DrawArc's convention). Dragging anywhere inside
// the dial updates the value and fires CircularDialChanged.
class CircularDial : public Element
{
public:
    CircularDial(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    void setValue(float value);
    float getValue() const { return mValue; }

    void setRange(float minValue, float maxValue);
    float getMinValue() const { return mMinValue; }
    float getMaxValue() const { return mMaxValue; }

    // Angles in degrees. 0 = right, positive = clockwise. Defaults to a
    // 270-degree arc from bottom-left (-135) to bottom-right (+135).
    void setAngleRange(float startAngle, float endAngle);
    float getStartAngle() const { return mStartAngle; }
    float getEndAngle() const { return mEndAngle; }

    void setStep(float step) { mStep = step; }
    float getStep() const { return mStep; }

    void setDialStyle(DialStyle style) { mStyle = style; }
    DialStyle getDialStyle() const { return mStyle; }

    void setActiveColor(const Color& c) { mActiveColor = c; }
    void setInactiveColor(const Color& c) { mInactiveColor = c; }
    const Color& getActiveColor() const { return mActiveColor; }
    const Color& getInactiveColor() const { return mInactiveColor; }

    void setTickCount(int count) { mTickCount = count; }
    int getTickCount() const { return mTickCount; }

    void setShowValue(bool show) { mShowValue = show; }
    bool isShowingValue() const { return mShowValue; }

    void setShowNeedle(bool show) { mShowNeedle = show; }
    bool isShowingNeedle() const { return mShowNeedle; }

private:
    float valueToAngle(float value) const;
    float angleToValue(float angle) const;
    float valueToFraction(float value) const;
    float snapToStep(float value) const;

    void drawArcStyle(BatchRenderer* batch, int cx, int cy, int radius,
                      const Color& active, const Color& inactive, float frac) const;
    void drawTicksStyle(BatchRenderer* batch, int cx, int cy, int radius,
                        const Color& active, const Color& inactive, float frac) const;
    void drawSegmentedRingStyle(BatchRenderer* batch, int cx, int cy, int radius,
                                const Color& active, const Color& inactive, float frac) const;

    float mMinValue;
    float mMaxValue;
    float mValue;
    float mStartAngle;
    float mEndAngle;
    float mStep;
    bool mDragging;
    DialStyle mStyle;
    Color mActiveColor;
    Color mInactiveColor;
    int mTickCount;
    bool mShowValue;
    bool mShowNeedle;
};

} // namespace UI
} // namespace Aurora
