#include "Aurora/UI/Widgets/RadioButton.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

RadioButton::RadioButton(Environment* env, Element* parent, int id, const IntRect& rect)
    : Element(env, parent, id, rect)
    , mChecked(false)
    , mHovered(false)
{
    setType(ElementType::RadioButton);
}

void RadioButton::uncheckSiblings()
{
    if (!mParent)
        return;
    for (Element* sibling : mParent->getChildren())
    {
        if (sibling != this && sibling->getType() == ElementType::RadioButton)
            static_cast<RadioButton*>(sibling)->setChecked(false);
    }
}

void RadioButton::setChecked(bool checked)
{
    if (mChecked == checked)
        return;
    mChecked = checked;
    if (mChecked)
        uncheckSiblings();

    Event evt;
    evt.type = EventType::RadioChanged;
    evt.caller = this;
    evt.mouseX = 0;
    evt.mouseY = 0;

    if (mParent)
        mParent->onEvent(evt);
}

bool RadioButton::onEvent(const Event& event)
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
                setChecked(true);
            return true;

        default:
            break;
    }

    return Element::onEvent(event);
}

void RadioButton::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    const int diameter = skin->getSize(DefaultSize::CheckBoxWidth);
    const int radius = diameter / 2;
    const int cx = rectLeft(mAbsoluteRect) + radius;
    const int cy = rectTop(mAbsoluteRect) + rectHeight(mAbsoluteRect) / 2;

    Color fill = skin->getColor(DefaultColor::Window);
    batch->SetColor(fill.r, fill.g, fill.b, fill.a);
    batch->DrawCircle(static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(radius), 16);

    Color ring = skin->getColor(DefaultColor::Shadow);
    batch->SetColor(ring.r, ring.g, ring.b, ring.a);
    batch->DrawRing(static_cast<float>(cx), static_cast<float>(cy),
                    static_cast<float>(radius - 1), static_cast<float>(radius), true, 16);

    if (mChecked)
    {
        Color dotColor = mEnabled ? skin->getColor(DefaultColor::ButtonText)
                                  : skin->getColor(DefaultColor::GrayText);
        batch->SetColor(dotColor.r, dotColor.g, dotColor.b, dotColor.a);
        batch->DrawCircle(static_cast<float>(cx), static_cast<float>(cy),
                          static_cast<float>(radius) * 0.45f, 12);
    }

    if (mHovered)
    {
        Color hover = skin->getColor(DefaultColor::Highlight);
        hover.setAlpha(40);
        batch->SetColor(hover.r, hover.g, hover.b, hover.a);
        batch->DrawRing(static_cast<float>(cx), static_cast<float>(cy),
                        static_cast<float>(radius - 2), static_cast<float>(radius), true, 16);
    }

    if (!mText.empty())
    {
        Color textColor = mEnabled ? skin->getColor(DefaultColor::ButtonText)
                                   : skin->getColor(DefaultColor::GrayText);

        Font* font = skin->getFont();
        const int fontSize = kDefaultFontSize;
        int textX = cx + radius + skin->getSize(DefaultSize::TextDistanceX);
        int textY = rectTop(mAbsoluteRect) +
                    (rectHeight(mAbsoluteRect) - font->getLineHeight(fontSize)) / 2;

        font->drawText(batch, mText, textX, textY, fontSize, textColor);
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
