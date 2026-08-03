#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

// Purely a display widget - no interaction, unlike ScrollBar/Slider.
class ProgressBar : public Element
{
public:
    ProgressBar(Environment* env, Element* parent, int id, const IntRect& rect,
               bool horizontal = true);

    virtual void draw() override;

    void setRange(float min, float max);
    float getMin() const { return mMin; }
    float getMax() const { return mMax; }

    void setValue(float value);
    float getValue() const { return mValue; }

    // 0..1, independent of the min/max range - handy for a plain percentage bar.
    void setFraction(float fraction);
    float getFraction() const;

    bool isHorizontal() const { return mHorizontal; }

    // Centered "NN%" label over the bar, based on getFraction() - on by
    // default, since a bare bar with no number is rarely what's wanted.
    void setShowPercentage(bool show) { mShowPercentage = show; }
    bool getShowPercentage() const { return mShowPercentage; }

private:
    float mMin;
    float mMax;
    float mValue;
    bool mHorizontal;
    bool mShowPercentage;
};

} // namespace UI
} // namespace Aurora
