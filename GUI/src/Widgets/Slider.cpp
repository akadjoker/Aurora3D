#include "Aurora/UI/Widgets/Slider.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

namespace
{
const int kThumbSize = 14;
}

Slider::Slider(Environment* env, Element* parent, int id, const IntRect& rect, bool horizontal)
    : Element(env, parent, id, rect)
    , mMin(0.0f)
    , mMax(1.0f)
    , mValue(0.0f)
    , mHorizontal(horizontal)
    , mDragging(false)
    , mHovered(false)
{
    setType(ElementType::Slider);
}

void Slider::setRange(float min, float max)
{
    mMin = min;
    mMax = Max(max, min);
    mValue = Clamp(mValue, mMin, mMax);
}

void Slider::setValue(float value)
{
    float clamped = Clamp(value, mMin, mMax);
    if (clamped == mValue)
        return;
    mValue = clamped;
    notifyChanged();
}

void Slider::notifyChanged()
{
    Event evt;
    evt.type = EventType::SliderChanged;
    evt.caller = this;
    if (mParent)
        mParent->onEvent(evt);
}

IntRect Slider::getThumbRect() const
{
    float range = mMax - mMin;
    float fraction = range > 0.0f ? (mValue - mMin) / range : 0.0f;

    if (mHorizontal)
    {
        int track = mRelativeRect.width - kThumbSize;
        int x = static_cast<int>(fraction * track);
        return IntRect(x, 0, kThumbSize, mRelativeRect.height);
    }
    else
    {
        int track = mRelativeRect.height - kThumbSize;
        // Value increases upward, matching ScrollBar/vertical convention elsewhere.
        int y = static_cast<int>((1.0f - fraction) * track);
        return IntRect(0, y, mRelativeRect.width, kThumbSize);
    }
}

float Slider::valueFromMousePos(int x, int y) const
{
    float range = mMax - mMin;
    if (range <= 0.0f)
        return mMin;

    if (mHorizontal)
    {
        int track = mRelativeRect.width - kThumbSize;
        if (track <= 0)
            return mMin;
        int local = x - rectLeft(mAbsoluteRect) - kThumbSize / 2;
        float fraction = Clamp(static_cast<float>(local) / static_cast<float>(track), 0.0f, 1.0f);
        return mMin + fraction * range;
    }
    else
    {
        int track = mRelativeRect.height - kThumbSize;
        if (track <= 0)
            return mMin;
        int local = y - rectTop(mAbsoluteRect) - kThumbSize / 2;
        float fraction = Clamp(static_cast<float>(local) / static_cast<float>(track), 0.0f, 1.0f);
        return mMin + (1.0f - fraction) * range;
    }
}

bool Slider::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::ElementHovered:
            mHovered = true;
            return true;

        case EventType::ElementLeft:
            mHovered = false;
            return true;

        case EventType::MousePressed:
            if (isPointInside(event.mouseX, event.mouseY))
            {
                mEnvironment->setFocus(this);
                mDragging = true;
                setValue(valueFromMousePos(event.mouseX, event.mouseY));
            }
            return true;

        case EventType::MouseMoved:
            if (mDragging)
                setValue(valueFromMousePos(event.mouseX, event.mouseY));
            return true;

        case EventType::MouseReleased:
        case EventType::ElementFocusLost:
            mDragging = false;
            return true;

        default:
            break;
    }

    return Element::onEvent(event);
}

void Slider::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    // Thin track, centered in the widget's own rect.
    IntRect track = mAbsoluteRect;
    if (mHorizontal)
    {
        track.y += mAbsoluteRect.height / 2 - 2;
        track.height = 4;
    }
    else
    {
        track.x += mAbsoluteRect.width / 2 - 2;
        track.width = 4;
    }
    skin->drawSunkenPane(skin->getColor(DefaultColor::Window), false, true, track, &mAbsoluteClippingRect);

    IntRect thumbRel = getThumbRect();
    IntRect thumb(rectLeft(mAbsoluteRect) + thumbRel.x, rectTop(mAbsoluteRect) + thumbRel.y,
                 thumbRel.width, thumbRel.height);

    Color thumbColor = (mDragging || mHovered) ? skin->getColor(DefaultColor::ActiveBorder)
                                               : skin->getColor(DefaultColor::Face);
    skin->drawButtonPaneStandard(thumb, &mAbsoluteClippingRect);
    if (mDragging || mHovered)
    {
        IntRect innerThumb(thumb.x + 2, thumb.y + 2, thumb.width - 4, thumb.height - 4);
        skin->draw2DRectangle(thumbColor, innerThumb, &mAbsoluteClippingRect);
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
