#include "Aurora/UI/Widgets/DragFloat.h"
#include "Aurora/UI/Widgets/EditBox.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

#include <cstdio>
#include <cstdlib>

namespace Aurora
{
namespace UI
{

DragFloat::DragFloat(Environment* env, Element* parent, int id, const IntRect& rect)
    : Element(env, parent, id, rect)
    , mValue(0.0f)
    , mMin(0.0f)
    , mMax(0.0f)
    , mHasRange(false)
    , mSpeed(0.05f)
    , mDecimals(2)
    , mDragging(false)
    , mDraggedPastThreshold(false)
    , mDragStartX(0)
    , mDragStartValue(0.0f)
    , mHovered(false)
    , mLastClickTime(0.0)
    , mEditBox(nullptr)
    , mOpening(false)
{
    setType(ElementType::DragFloat);
}

DragFloat::~DragFloat()
{
    
}

void DragFloat::setRange(float min, float max)
{
    mHasRange = true;
    mMin = min;
    mMax = Max(max, min);
    mValue = Clamp(mValue, mMin, mMax);
}

void DragFloat::clearRange()
{
    mHasRange = false;
}

void DragFloat::setValue(float value)
{
    float clamped = mHasRange ? Clamp(value, mMin, mMax) : value;
    if (clamped == mValue)
        return;
    mValue = clamped;
    notifyChanged();
}

void DragFloat::notifyChanged()
{
    Event evt;
    evt.type = EventType::DragFloatChanged;
    evt.caller = this;
    if (mParent)
        mParent->onEvent(evt);
}

std::string DragFloat::formatValue() const
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", mDecimals, mValue);
    return buf;
}

void DragFloat::beginEdit()
{
    if (mEditBox)
        return;

    mEditBox = mEnvironment->addEditBox(IntRect(0, 0, mRelativeRect.width, mRelativeRect.height),
                                        this, -1, formatValue());
    if (!mEditBox)
        return;

    mOpening = true;
    mEnvironment->setFocus(mEditBox);
    mOpening = false;
}

void DragFloat::commitEdit()
{
    if (!mEditBox)
        return;

    EditBox* toDelete = mEditBox;
    mEditBox = nullptr; // clear first - reentrant FocusLost must see "already closed"

    float parsed = static_cast<float>(std::atof(toDelete->getText().c_str()));
    mEnvironment->removeFocus(toDelete);
    removeChild(toDelete);
    delete toDelete;

    setValue(parsed);
}

void DragFloat::cancelEdit()
{
    if (!mEditBox)
        return;

    EditBox* toDelete = mEditBox;
    mEditBox = nullptr;

    mEnvironment->removeFocus(toDelete);
    removeChild(toDelete);
    delete toDelete;
}

bool DragFloat::onEvent(const Event& event)
{
    if (mEditBox)
    {
        switch (event.type)
        {
            case EventType::EditBoxEnter:
                if (event.caller == mEditBox)
                {
                    commitEdit();
                    return true;
                }
                break;

            case EventType::ElementFocusLost:
                if (event.caller == mEditBox && !mOpening)
                {
                    commitEdit();
                    return true;
                }
                break;

            case EventType::KeyReleased:
                if (event.keyCode == 256) // KEY_ESCAPE
                {
                    cancelEdit();
                    return true;
                }
                break;

            default:
                break;
        }
        return Element::onEvent(event);
    }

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
                mDraggedPastThreshold = false;
                mDragStartX = event.mouseX;
                mDragStartValue = mValue;
            }
            return true;

        case EventType::MouseMoved:
            if (mDragging)
            {
                int dx = event.mouseX - mDragStartX;
                if (!mDraggedPastThreshold && (dx > 2 || dx < -2))
                    mDraggedPastThreshold = true;

                if (mDraggedPastThreshold)
                    setValue(mDragStartValue + static_cast<float>(dx) * mSpeed);
            }
            return true;

        case EventType::MouseReleased:
            if (mDragging && !mDraggedPastThreshold && isPointInside(event.mouseX, event.mouseY))
            {
                double now = nowMs();
                bool doubleClick = (now - mLastClickTime) < 400.0;
                mLastClickTime = now;
                if (doubleClick)
                    beginEdit();
            }
            mDragging = false;
            return true;

        case EventType::ElementFocusLost:
            mDragging = false;
            return true;

        default:
            break;
    }

    return Element::onEvent(event);
}

void DragFloat::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    if (!mEditBox)
    {
        Color bg = (mDragging || mHovered) ? skin->getColor(DefaultColor::Editable)
                                           : skin->getColor(DefaultColor::Window);
        skin->drawSunkenPane(bg, false, true, mAbsoluteRect, &mAbsoluteClippingRect);

        Font* font = skin->getFont();
        const int fontSize = kDefaultFontSize;
        std::string text = formatValue();
        int textWidth = font->getTextWidth(batch, text, fontSize);
        int textX = alignTextX(rectLeft(mAbsoluteRect), mAbsoluteRect.width, textWidth, TextAlign::Center);
        int textY = rectTop(mAbsoluteRect) + (mAbsoluteRect.height - font->getLineHeight(fontSize)) / 2;

        Color textColor = mEnabled ? skin->getColor(DefaultColor::ButtonText)
                                   : skin->getColor(DefaultColor::GrayText);
        font->drawText(batch, text, textX, textY, fontSize, textColor);

        // Small drag-direction chevrons at both edges, hinting this field
        // scrubs left/right - only shown on hover, so it doesn't clutter a
        // packed property grid at rest.
        if (mHovered && !mDragging)
        {
            Color arrowColor = skin->getColor(DefaultColor::GrayText);
            batch->SetColor(arrowColor.r, arrowColor.g, arrowColor.b, arrowColor.a);
            float cy = static_cast<float>(rectTop(mAbsoluteRect) + mAbsoluteRect.height / 2);
            float lx = static_cast<float>(rectLeft(mAbsoluteRect) + 4);
            float rx = static_cast<float>(rectRight(mAbsoluteRect) - 4);
            batch->DrawTriangle(lx + 5, cy - 4, lx + 5, cy + 4, lx, cy);
            batch->DrawTriangle(rx - 5, cy - 4, rx - 5, cy + 4, rx, cy);
        }
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
