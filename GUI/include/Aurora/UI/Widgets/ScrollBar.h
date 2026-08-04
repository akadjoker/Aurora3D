#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

class Button;

class ScrollBar : public Element
{
public:
    ScrollBar(Environment* env, Element* parent, int id, const IntRect& rect,
              bool horizontal);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;
    virtual void setRelativeRect(const IntRect& rect) override;

    void setMin(int minVal) { setRange(minVal, mMax); }
    void setMax(int maxVal) { setRange(mMin, maxVal); }
    void setRange(int minVal, int maxVal);

    int getMin() const { return mMin; }
    int getMax() const { return mMax; }
    int getSmallStep() const { return mSmallStep; }
    int getLargeStep() const { return mLargeStep; }
    void setSmallStep(int step) { mSmallStep = step; }
    void setLargeStep(int step) { mLargeStep = step; }

    int getPos() const { return mPos; }
    void setPos(int pos);

    bool isHorizontal() const { return mHorizontal; }

    static const int UpButtonId = -200;
    static const int DownButtonId = -201;

private:
    void clampPos();
    void refreshControls();
    void updateThumbGeometry();
    int getPosFromMousePos(int x, int y) const;
    void notifyChanged();

    int mMin;
    int mMax;
    int mPos;
    int mSmallStep;
    int mLargeStep;

    bool mHorizontal;
    bool mDragging;
    bool mDraggedBySlider;
    bool mTrayClick;
    int mDesiredPos;

    Button* mUpButton;
    Button* mDownButton;

    IntRect mSliderRect;
};

} // namespace UI
} // namespace Aurora
