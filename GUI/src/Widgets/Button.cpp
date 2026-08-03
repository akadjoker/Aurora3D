#include "Aurora/UI/Widgets/Button.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

Button::Button(Environment* env, Element* parent, int id, const IntRect& rect)
    : Element(env, parent, id, rect)
    , mPressed(false)
    , mPushButton(false)
    , mDrawBorder(true)
    , mHovered(false)
    , mIconDraw(nullptr)
    , mIconDrawUserData(nullptr)
{
    setType(ElementType::Button);
}

void Button::setPressed(bool pressed)
{
    mPressed = pressed;
}

bool Button::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::ElementHovered:
            mHovered = true;
            return true;

        case EventType::ElementLeft:
            mHovered = false;
            if (!mPushButton)
                mPressed = false;
            return true;

        case EventType::MousePressed:
            if (!mPushButton)
                mPressed = true;
            else
                mPressed = !mPressed;
            return true;

        case EventType::MouseReleased:
        {
            bool wasPressed = mPressed;
            if (!mPushButton)
                mPressed = false;
 
            if (wasPressed && isPointInside(event.mouseX, event.mouseY))
            {
                Event clickEvent;
                clickEvent.type = EventType::ButtonClicked;
                clickEvent.caller = this;
                clickEvent.mouseX = event.mouseX;
                clickEvent.mouseY = event.mouseY;

                if (mParent)
                    mParent->onEvent(clickEvent);
            }
            return true;
        }

        default:
            break;
    }

    return Element::onEvent(event);
}

void Button::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    // Draw background using Irrlicht theme colors.
    if (mPressed)
    {
        if (mPushButton)
        {
            // Toggle-active look: flat highlight box, not the momentary
            // "held down" 3D bevel — reads as "selected", not "stuck".
            skin->draw2DRectangle(skin->getColor(DefaultColor::Highlight), mAbsoluteRect, &mAbsoluteClippingRect);
        }
        else
        {
            skin->drawButtonPanePressed(mAbsoluteRect, &mAbsoluteClippingRect);
        }
    }
    else
    {
        skin->drawButtonPaneStandard(mAbsoluteRect, &mAbsoluteClippingRect);

        // Hover overlay: subtle light tint so it stays within the grey theme.
        if (mHovered)
        {
            Color hover = skin->getColor(DefaultColor::Light);
            hover.setAlpha(60); // ~25% overlay
            skin->draw2DRectangle(hover, mAbsoluteRect, &mAbsoluteClippingRect);
        }
    }

    if (mIconDraw)
    {
        mIconDraw(batch, mAbsoluteRect, mPressed, mHovered, mIconDrawUserData);
    }
    // Draw text centered
    else if (!mText.empty())
    {
        Color textColor = mEnabled ? skin->getColor(DefaultColor::ButtonText)
                                   : skin->getColor(DefaultColor::GrayText);

        Font* font = skin->getFont();
        const int fontSize = kDefaultFontSize;
        int textW = font->getTextWidth(batch, mText, fontSize);
        int textH = font->getLineHeight(fontSize);
        int x = rectLeft(mAbsoluteRect) +
                (rectWidth(mAbsoluteRect) - textW) / 2;
        int y = rectTop(mAbsoluteRect) +
                (rectHeight(mAbsoluteRect) - textH) / 2;

        // Slight offset when pressed
        if (mPressed)
        {
            x += skin->getSize(DefaultSize::ButtonPressedTextOffsetX);
            y += skin->getSize(DefaultSize::ButtonPressedTextOffsetY);
        }

        font->drawText(batch, mText, x, y, fontSize, textColor);
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
