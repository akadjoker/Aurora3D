#include "Aurora/UI/Widgets/Switch.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

Switch::Switch(Environment* env, Element* parent, int id, const IntRect& rect)
    : Element(env, parent, id, rect)
    , mChecked(false)
    , mHovered(false)
{
    setType(ElementType::Switch);
}

void Switch::setChecked(bool checked)
{
    if (mChecked == checked)
        return;
    mChecked = checked;

    Event evt;
    evt.type = EventType::SwitchChanged;
    evt.caller = this;
    if (mParent)
        mParent->onEvent(evt);
}

bool Switch::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::ElementHovered:
            mHovered = true;
            return true;

        case EventType::ElementLeft:
            mHovered = false;
            return true;

        case EventType::MouseReleased:
            if (isPointInside(event.mouseX, event.mouseY))
                setChecked(!mChecked);
            return true;

        default:
            break;
    }

    return Element::onEvent(event);
}

void Switch::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    // Flat pill: a plain rect background (matches the flat Dark theme -
    // no bevel) with a smaller, clearly-inset knob rect that slides from
    // the left edge to the right edge. Deliberately not using DrawCircle
    // here (an earlier round-knob version rendered as only a half-visible
    // circle on ON) - flat rects have no such edge case.
    int h = rectHeight(mAbsoluteRect);
    int left = rectLeft(mAbsoluteRect);
    int right = rectRight(mAbsoluteRect);
    int top = rectTop(mAbsoluteRect);

    Color pillColor = mChecked ? skin->getColor(DefaultColor::ActiveBorder)
                               : skin->getColor(DefaultColor::Shadow);
    if (mHovered)
        pillColor.setAlpha(220);
    skin->draw2DRectangle(pillColor, IntRect(left, top, right - left, h), &mAbsoluteClippingRect);

    // Knob: slides to the right edge when checked, left edge when not.
    const int margin = 3;
    int knobSize = h - margin * 2;
    int knobX = mChecked ? (right - margin - knobSize) : (left + margin);
    Color knobColor = skin->getColor(DefaultColor::ButtonText);
    skin->draw2DRectangle(knobColor, IntRect(knobX, top + margin, knobSize, knobSize), &mAbsoluteClippingRect);

    if (!mText.empty())
    {
        Color textColor = mEnabled ? skin->getColor(DefaultColor::ButtonText)
                                   : skin->getColor(DefaultColor::GrayText);
        Font* font = skin->getFont();
        const int fontSize = kDefaultFontSize;
        int textX = right + skin->getSize(DefaultSize::TextDistanceX) + 4;
        int textY = rectTop(mAbsoluteRect) + (h - font->getLineHeight(fontSize)) / 2;
        font->drawText(batch, mText, textX, textY, fontSize, textColor);
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
