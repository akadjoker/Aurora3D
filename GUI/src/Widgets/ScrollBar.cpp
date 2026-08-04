#include "Aurora/UI/Widgets/ScrollBar.h"
#include "Aurora/UI/Widgets/Button.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

ScrollBar::ScrollBar(Environment* env, Element* parent, int id, const IntRect& rect,
                   bool horizontal)
    : Element(env, parent, id, rect)
    , mMin(0)
    , mMax(100)
    , mPos(0)
    , mSmallStep(10)
    , mLargeStep(50)
    , mHorizontal(horizontal)
    , mDragging(false)
    , mDraggedBySlider(false)
    , mTrayClick(false)
    , mDesiredPos(0)
    , mUpButton(nullptr)
    , mDownButton(nullptr)
{
    setType(ElementType::ScrollBar);
    refreshControls();
    updateThumbGeometry();
}

void ScrollBar::refreshControls()
{
    int btnSize = mHorizontal ? mRelativeRect.height : mRelativeRect.width;

    if (mHorizontal)
    {
        IntRect upRect(0, 0, btnSize, mRelativeRect.height);
        IntRect downRect(mRelativeRect.width - btnSize, 0, btnSize, mRelativeRect.height);

        if (mUpButton) mUpButton->setRelativeRect(upRect);
        else mUpButton = mEnvironment->addButton(upRect, this, UpButtonId, "<");
        if (mDownButton) mDownButton->setRelativeRect(downRect);
        else mDownButton = mEnvironment->addButton(downRect, this, DownButtonId, ">");
    }
    else
    {
        IntRect upRect(0, 0, mRelativeRect.width, btnSize);
        IntRect downRect(0, mRelativeRect.height - btnSize, mRelativeRect.width, btnSize);

        if (mUpButton) mUpButton->setRelativeRect(upRect);
        else mUpButton = mEnvironment->addButton(upRect, this, UpButtonId, "^");
        if (mDownButton) mDownButton->setRelativeRect(downRect);
        else mDownButton = mEnvironment->addButton(downRect, this, DownButtonId, "v");
    }

    if (mUpButton)
        mUpButton->setSubElement(true);
    if (mDownButton)
        mDownButton->setSubElement(true);
}

void ScrollBar::setRelativeRect(const IntRect& rect)
{
    Element::setRelativeRect(rect);
    refreshControls();
    updateThumbGeometry();
}

void ScrollBar::setRange(int minVal, int maxVal)
{
    mMin = minVal;
    mMax = Max(maxVal, minVal);
    clampPos();
    updateThumbGeometry();
}

void ScrollBar::updateThumbGeometry()
{
    int range = mMax - mMin;
    if (range <= 0)
    {
        if (mHorizontal)
            setRect(mSliderRect, 0, 0, mRelativeRect.width, mRelativeRect.height);
        else
            setRect(mSliderRect, 0, 0, mRelativeRect.width, mRelativeRect.height);
        return;
    }

    if (mHorizontal)
    {
        int btnSize = mRelativeRect.height;
        int track = mRelativeRect.width - 2 * btnSize;
        if (track <= 0)
        {
            setRect(mSliderRect, btnSize, 0, 0, mRelativeRect.height);
            return;
        }
        int thumbSize = track / (range + 1);
        if (thumbSize < btnSize)
            thumbSize = btnSize;
        int usable = track - thumbSize;
        int drawPos = (mPos - mMin) * usable / range;
        setRect(mSliderRect, btnSize + drawPos, 0, thumbSize, mRelativeRect.height);
    }
    else
    {
        int btnSize = mRelativeRect.width;
        int track = mRelativeRect.height - 2 * btnSize;
        if (track <= 0)
        {
            setRect(mSliderRect, 0, btnSize, mRelativeRect.width, 0);
            return;
        }
        int thumbSize = track / (range + 1);
        if (thumbSize < btnSize)
            thumbSize = btnSize;
        int usable = track - thumbSize;
        int drawPos = (mPos - mMin) * usable / range;
        setRect(mSliderRect, 0, btnSize + drawPos, mRelativeRect.width, thumbSize);
    }
}

void ScrollBar::clampPos()
{
    if (mPos < mMin)
        mPos = mMin;
    if (mPos > mMax)
        mPos = mMax;
}

void ScrollBar::setPos(int pos)
{
    if (mPos == pos)
        return;
    mPos = pos;
    clampPos();
    updateThumbGeometry();
    notifyChanged();
}

void ScrollBar::notifyChanged()
{
    Event evt;
    evt.type = EventType::ScrollBarChanged;
    evt.caller = this;
    evt.mouseX = 0;
    evt.mouseY = 0;

    if (mParent)
        mParent->onEvent(evt);
}

int ScrollBar::getPosFromMousePos(int x, int y) const
{
    int range = mMax - mMin;
    if (range <= 0)
        return mMin;

    int absX = rectLeft(mAbsoluteRect);
    int absY = rectTop(mAbsoluteRect);

    if (mHorizontal)
    {
        int btnSize = mRelativeRect.height;
        int track = mRelativeRect.width - 2 * btnSize;
        if (track <= 0)
            return mMin;
        int p = x - absX - btnSize;
        int pos = mMin + p * range / track;
        return pos;
    }
    else
    {
        int btnSize = mRelativeRect.width;
        int track = mRelativeRect.height - 2 * btnSize;
        if (track <= 0)
            return mMin;
        int p = y - absY - btnSize;
        int pos = mMin + p * range / track;
        return pos;
    }
}

bool ScrollBar::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::ElementHovered:
        case EventType::ElementLeft:
            return true;

        case EventType::MouseWheel:
        {
            int delta = mHorizontal ? event.mouseWheel : -event.mouseWheel;
            setPos(mPos + delta * mSmallStep);
            return true;
        }

        case EventType::MousePressed:
        {
            if (!isPointInside(event.mouseX, event.mouseY))
                return true;

            mEnvironment->setFocus(this);
            mDragging = true;
            mDraggedBySlider = UI::isPointInside(mSliderRect,
                                                   event.mouseX - rectLeft(mAbsoluteRect),
                                                   event.mouseY - rectTop(mAbsoluteRect));
            mTrayClick = !mDraggedBySlider;
            mDesiredPos = getPosFromMousePos(event.mouseX, event.mouseY);

            if (mDraggedBySlider)
                updateThumbGeometry();
            else if (mTrayClick)
                setPos(mDesiredPos);

            return true;
        }

        case EventType::MouseMoved:
        {
            if (!mDragging)
                return true;

            if (mDraggedBySlider)
            {
                setPos(getPosFromMousePos(event.mouseX, event.mouseY));
            }
            else if (mTrayClick)
            {
                mDesiredPos = getPosFromMousePos(event.mouseX, event.mouseY);

                int delta = mDesiredPos - mPos;
                if (delta > mLargeStep)
                    setPos(mPos + mLargeStep);
                else if (delta < -mLargeStep)
                    setPos(mPos - mLargeStep);
                else
                    setPos(mDesiredPos);

                if (UI::isPointInside(mSliderRect,
                                      event.mouseX - rectLeft(mAbsoluteRect),
                                      event.mouseY - rectTop(mAbsoluteRect)))
                {
                    mDraggedBySlider = true;
                    mTrayClick = false;
                }
            }
            return true;
        }

        case EventType::MouseReleased:
        {
            mDragging = false;
            mDraggedBySlider = false;
            mTrayClick = false;
            return true;
        }

        case EventType::ButtonClicked:
        {
            if (event.caller == mUpButton)
            {
                setPos(mPos - mSmallStep);
                return true;
            }
            if (event.caller == mDownButton)
            {
                setPos(mPos + mSmallStep);
                return true;
            }
            break;
        }

        default:
            break;
    }

    return Element::onEvent(event);
}

void ScrollBar::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    updateThumbGeometry();

    // Background track.
    IntRect trackRect = mAbsoluteRect;
    skin->draw2DRectangle(skin->getColor(DefaultColor::ScrollBar), trackRect, &mAbsoluteClippingRect);

    // Thumb.
    IntRect thumbRect;
    setRect(thumbRect,
            rectLeft(mAbsoluteRect) + mSliderRect.x,
            rectTop(mAbsoluteRect) + mSliderRect.y,
            mSliderRect.width, mSliderRect.height);
    skin->drawButtonPaneStandard(thumbRect, &mAbsoluteClippingRect);

    // Arrow buttons.
    Element::draw();
}

} // namespace UI
} // namespace Aurora
