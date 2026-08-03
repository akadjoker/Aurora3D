#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

// Continuous float value along a track with a draggable thumb - unlike
// ScrollBar (integer position, page-sized track for scrolling content),
// this is for editing a single float (e.g. a property value). Click
// anywhere on the track to jump the thumb there; drag the thumb for
// finer control. Fires SliderChanged.
class Slider : public Element
{
public:
    Slider(Environment* env, Element* parent, int id, const IntRect& rect,
           bool horizontal = true);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    void setRange(float min, float max);
    float getMin() const { return mMin; }
    float getMax() const { return mMax; }

    void setValue(float value);
    float getValue() const { return mValue; }

    bool isHorizontal() const { return mHorizontal; }

private:
    IntRect getThumbRect() const;
    float valueFromMousePos(int x, int y) const;
    void notifyChanged();

    float mMin;
    float mMax;
    float mValue;
    bool mHorizontal;
    bool mDragging;
    bool mHovered;
};

} // namespace UI
} // namespace Aurora
