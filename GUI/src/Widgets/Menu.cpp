#include "Aurora/UI/Widgets/Menu.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

Menu::Menu(Environment* env, Element* parent, int id, const IntRect& rect)
    : ContextMenu(env, parent, id, rect, false, true)
{
    setType(ElementType::Menu);
    setNotClipped(false);
    recalculateSize();
}

void Menu::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment ? mEnvironment->getSkin() : nullptr;
    BatchRenderer* batch = mEnvironment ? mEnvironment->getBatchRenderer() : nullptr;
    if (!skin || !batch)
        return;

    applyClip(batch);

    // Draw toolbar-style background.
    skin->draw2DRectangle(skin->getColor(DefaultColor::Face), mAbsoluteRect, &mAbsoluteClippingRect);

    // Bottom shadow line for visual separation from the client area.
    IntRect bottomLine = mAbsoluteRect;
    bottomLine.y = rectBottom(mAbsoluteRect) - 1;
    bottomLine.height = 1;
    skin->draw2DRectangle(skin->getColor(DefaultColor::Shadow), bottomLine, &mAbsoluteClippingRect);

    Font* font = skin->getFont();
    const int fontSize = kDefaultFontSize;
    const int lineHeight = font ? font->getLineHeight(fontSize) : 16;

    for (int i = 0; i < static_cast<int>(mItems.size()); ++i)
    {
        const Item& item = mItems[i];
        if (item.separator)
            continue;

        IntRect itemRect = getItemRect(item, mAbsoluteRect);

        if (i == mHighlighted && item.enabled)
        {
            skin->drawSunkenPane(skin->getColor(DefaultColor::Face), true, true,
                                 itemRect, &mAbsoluteClippingRect);
        }

        Color textColor = skin->getColor(DefaultColor::ButtonText);
        if (i == mHighlighted)
            textColor = skin->getColor(DefaultColor::HighlightText);
        if (!item.enabled)
            textColor = skin->getColor(DefaultColor::GrayText);

        if (font && !item.text.empty())
        {
            int textW = font->getTextWidth(batch, item.text, fontSize);
            int textH = lineHeight;
            int x = rectLeft(itemRect) + (rectWidth(itemRect) - textW) / 2;
            int y = rectTop(itemRect) + (rectHeight(itemRect) - textH) / 2;
            font->drawText(batch, item.text, x, y, fontSize, textColor);
        }
    }

    // Draw children: this makes the open submenus appear on top of the menu bar.
    Element::draw();
}

bool Menu::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::ElementFocusLost:
            if (event.caller == this && !isMyChild(event.related))
            {
                closeAllSubMenus();
                mHighlighted = -1;
            }
            return false;

        case EventType::MousePressed:
        {
            if (!mEnvironment->hasFocus(this))
                mEnvironment->setFocus(this);
            if (mParent)
                mParent->bringToFront(this);

            bool shouldCloseSubMenu = hasOpenSubMenu();
            if (!UI::isPointInside(mAbsoluteClippingRect, event.mouseX, event.mouseY))
                shouldCloseSubMenu = false;

            highlight(event.mouseX, event.mouseY, true);
            if (shouldCloseSubMenu)
                mEnvironment->removeFocus(this);

            return true;
        }

        case EventType::MouseReleased:
        {
            int result = sendClick(event.mouseX, event.mouseY);
            if ((result == 0 || result == 1) && mEnvironment->hasFocus(this))
            {
                if (!UI::isPointInside(mAbsoluteClippingRect, event.mouseX, event.mouseY))
                    mEnvironment->removeFocus(this);
            }
            return true;
        }

        case EventType::MouseMoved:
            if (mEnvironment->hasFocus(this) && mHighlighted >= 0)
            {
                int oldHighlighted = mHighlighted;
                highlight(event.mouseX, event.mouseY, true);
                if (mHighlighted < 0)
                    mHighlighted = oldHighlighted;
            }
            return true;

        default:
            break;
    }

    return ContextMenu::onEvent(event);
}

void Menu::recalculateSize()
{
    Skin* skin = mEnvironment ? mEnvironment->getSkin() : nullptr;
    Font* font = skin ? skin->getFont() : nullptr;
    const int fontSize = kDefaultFontSize;
    const int lineHeight = font ? font->getLineHeight(fontSize) : 16;
    int height = lineHeight + 5;

    int parentWidth = mRelativeRect.width;
    if (mParent)
        parentWidth = mParent->getAbsoluteRect().width;

    int x = 0;
    for (Item& item : mItems)
    {
        if (item.separator)
        {
            item.width = 0;
            item.height = height;
        }
        else
        {
            item.width = 20 + (font ? font->getTextWidth(
                mEnvironment->getBatchRenderer(), item.text, fontSize) : 0);
            item.height = height;
        }

        item.pos = x;
        x += item.width;
    }

    IntRect newRect = mRelativeRect;
    newRect.x = 0;
    newRect.y = 0;
    newRect.width = parentWidth;
    newRect.height = height;
    setRelativeRect(newRect);

    // Reposition submenus below the corresponding top-level item.
    for (Item& item : mItems)
    {
        if (item.subMenu)
        {
            int subW = item.subMenu->getRelativeRect().width;
            int subH = item.subMenu->getRelativeRect().height;
            item.subMenu->setRelativeRect(IntRect(item.pos, height, subW, subH));
        }
    }
}

IntRect Menu::getItemRect(const Item& item, const IntRect& absolute) const
{
    IntRect r = absolute;
    r.x += item.pos;
    r.width = item.width;
    r.height = item.height;
    return r;
}

IntRect Menu::getItemHighlightRect(const Item& item, const IntRect& absolute) const
{
    return getItemRect(item, absolute);
}

} // namespace UI
} // namespace Aurora
