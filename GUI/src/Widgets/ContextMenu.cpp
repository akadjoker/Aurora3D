#include "Aurora/UI/Widgets/ContextMenu.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

#include <algorithm>

namespace Aurora
{
namespace UI
{

ContextMenu::ContextMenu(Environment* env, Element* parent, int id, const IntRect& rect,
                         bool getFocus, bool allowFocus)
    : Element(env, parent, id, rect)
    , mHighlighted(-1)
    , mCloseHandling(CloseHandling::Hide)
    , mAllowFocus(allowFocus)
{
    setType(ElementType::ContextMenu);
    setNotClipped(true);
    if (getFocus && mEnvironment)
        mEnvironment->setFocus(this);
}

ContextMenu::~ContextMenu()
{
    // Submenus are child elements; ~Element() will delete them.
    // Clear our item list first so we don't hold dangling pointers.
    mItems.clear();
}

int ContextMenu::addItem(const std::string& text, int commandId, bool enabled,
                         bool hasSubMenu, bool checked, bool autoChecking)
{
    return insertItem(static_cast<int>(mItems.size()), text, commandId, enabled,
                      hasSubMenu, checked, autoChecking);
}

int ContextMenu::insertItem(int index, const std::string& text, int commandId,
                            bool enabled, bool hasSubMenu, bool checked, bool autoChecking)
{
    Item item;
    item.text = text;
    item.commandId = commandId;
    item.enabled = enabled;
    item.checked = checked;
    item.autoChecking = autoChecking;
    item.separator = false;
    item.pos = 0;
    item.width = 0;
    item.height = 0;
    item.subMenu = nullptr;

    if (hasSubMenu)
    {
        item.subMenu = new ContextMenu(mEnvironment, this, commandId,
                                       IntRect(0, 0, 100, 100), false, false);
        item.subMenu->setVisible(false);
    }

    int result = index;
    if (index >= 0 && index < static_cast<int>(mItems.size()))
    {
        mItems.insert(mItems.begin() + index, item);
    }
    else
    {
        mItems.push_back(item);
        result = static_cast<int>(mItems.size()) - 1;
    }

    recalculateSize();
    notifyParentRecalculate();
    return result;
}

void ContextMenu::notifyParentRecalculate()
{
    if (mParent && (mParent->getType() == ElementType::ContextMenu || mParent->getType() == ElementType::Menu))
    {
        static_cast<ContextMenu*>(mParent)->recalculateSize();
    }
}

void ContextMenu::addSeparator()
{
    insertItem(static_cast<int>(mItems.size()), "", -1, true, false, false, false);
    mItems.back().separator = true;
}

const std::string& ContextMenu::getItemText(int index) const
{
    static const std::string empty;
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return empty;
    return mItems[index].text;
}

void ContextMenu::setItemText(int index, const std::string& text)
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return;
    mItems[index].text = text;
    recalculateSize();
    notifyParentRecalculate();
}

bool ContextMenu::isItemEnabled(int index) const
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return false;
    return mItems[index].enabled;
}

void ContextMenu::setItemEnabled(int index, bool enabled)
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return;
    mItems[index].enabled = enabled;
}

bool ContextMenu::isItemChecked(int index) const
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return false;
    return mItems[index].checked;
}

void ContextMenu::setItemChecked(int index, bool checked)
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return;
    mItems[index].checked = checked;
}

bool ContextMenu::isItemAutoChecking(int index) const
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return false;
    return mItems[index].autoChecking;
}

void ContextMenu::setItemAutoChecking(int index, bool autoChecking)
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return;
    mItems[index].autoChecking = autoChecking;
}

int ContextMenu::getItemCommandId(int index) const
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return -1;
    return mItems[index].commandId;
}

void ContextMenu::setItemCommandId(int index, int commandId)
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return;
    mItems[index].commandId = commandId;
}

ContextMenu* ContextMenu::getSubMenu(int index) const
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return nullptr;
    return mItems[index].subMenu;
}

void ContextMenu::setSubMenu(int index, ContextMenu* menu)
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return;

    Item& item = mItems[index];
    if (item.subMenu == menu)
        return;

    if (item.subMenu)
    {
        // Remove old submenu from our child list and delete it.
        item.subMenu->setVisible(false);
        if (item.subMenu->getParent() == this)
            removeChild(item.subMenu);
        delete item.subMenu;
    }

    item.subMenu = menu;
    if (item.subMenu)
    {
        item.subMenu->setVisible(false);
        if (item.subMenu->getParent() != this)
        {
            // Re-parent it if it lives elsewhere.
            if (item.subMenu->getParent())
                item.subMenu->getParent()->removeChild(item.subMenu);
            addChild(item.subMenu);
        }
    }

    recalculateSize();
    notifyParentRecalculate();
}

void ContextMenu::removeItem(int index)
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return;

    if (mItems[index].subMenu)
    {
        if (mItems[index].subMenu->getParent() == this)
            removeChild(mItems[index].subMenu);
        delete mItems[index].subMenu;
    }

    mItems.erase(mItems.begin() + index);
    recalculateSize();
    notifyParentRecalculate();
}

void ContextMenu::removeAllItems()
{
    for (Item& item : mItems)
    {
        if (item.subMenu)
        {
            if (item.subMenu->getParent() == this)
                removeChild(item.subMenu);
            delete item.subMenu;
        }
    }
    mItems.clear();
    recalculateSize();
    notifyParentRecalculate();
}

int ContextMenu::findItemWithCommandId(int commandId, int startIndex) const
{
    for (int i = startIndex; i < static_cast<int>(mItems.size()); ++i)
    {
        if (mItems[i].commandId == commandId)
            return i;
    }
    return -1;
}

void ContextMenu::setVisible(bool visible)
{
    mHighlighted = -1;
    closeAllSubMenus();
    Element::setVisible(visible);
}

void ContextMenu::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment ? mEnvironment->getSkin() : nullptr;
    BatchRenderer* batch = mEnvironment ? mEnvironment->getBatchRenderer() : nullptr;
    if (!skin || !batch)
        return;

    applyClip(batch);

    // Draw menu background / frame.
    skin->drawSunkenPane(skin->getColor(DefaultColor::Face), true, true,
                         mAbsoluteRect, &mAbsoluteClippingRect);

    Font* font = skin->getFont();
    const int fontSize = kDefaultFontSize;
    const int lineHeight = font ? font->getLineHeight(fontSize) : 16;

    for (int i = 0; i < static_cast<int>(mItems.size()); ++i)
    {
        const Item& item = mItems[i];
        IntRect itemRect = getItemRect(item, mAbsoluteRect);

        if (item.separator)
        {
            IntRect sepRect = mAbsoluteRect;
            sepRect.y += item.pos + 3;
            sepRect.height = 1;
            sepRect.x += 5;
            sepRect.width -= 10;
            skin->draw2DRectangle(skin->getColor(DefaultColor::Shadow), sepRect, &mAbsoluteClippingRect);

            sepRect.y += 1;
            skin->draw2DRectangle(skin->getColor(DefaultColor::HighLight), sepRect, &mAbsoluteClippingRect);
        }
        else
        {
            // Highlight
            if (i == mHighlighted && item.enabled)
            {
                IntRect hRect = getItemHighlightRect(item, mAbsoluteRect);
                skin->draw2DRectangle(skin->getColor(DefaultColor::Highlight), hRect, &mAbsoluteClippingRect);
            }

            // Checked symbol placeholder: a small rectangle if needed.
            if (item.checked)
            {
                IntRect checkRect = itemRect;
                checkRect.width = lineHeight;
                checkRect.x -= 2;
                skin->draw2DRectangle(skin->getColor(DefaultColor::ButtonText), checkRect, &mAbsoluteClippingRect);
            }

            // Text
            Color textColor = skin->getColor(DefaultColor::ButtonText);
            if (i == mHighlighted)
                textColor = skin->getColor(DefaultColor::HighlightText);
            if (!item.enabled)
                textColor = skin->getColor(DefaultColor::GrayText);

            if (font && !item.text.empty())
            {
                int textY = rectTop(itemRect) + (itemRect.height - lineHeight) / 2;
                font->drawText(batch, item.text, rectLeft(itemRect), textY,
                               fontSize, textColor);
            }

            // Submenu arrow (">" chevron, not a filled square) - drawn in
            // the dedicated right margin outside itemRect, same way the
            // checked-mark uses the left margin, so it never crowds long
            // item text.
            if (item.subMenu)
            {
                float ax = static_cast<float>(rectRight(itemRect) + 6);
                float ay = static_cast<float>(rectTop(itemRect) + itemRect.height / 2 - 4);
                batch->SetColor(textColor.r, textColor.g, textColor.b, textColor.a);
                batch->DrawTriangle(ax, ay, ax, ay + 8.0f, ax + 6.0f, ay + 4.0f);
            }
        }
    }

    Element::draw();
}

bool ContextMenu::onEvent(const Event& event)
{
    if (!mEnabled)
        return Element::onEvent(event);

    switch (event.type)
    {
        case EventType::ElementFocusLost:
            if (event.caller == this && !isMyChild(event.related))
            {
                closeAllSubMenus();
                mHighlighted = -1;

                Event closed;
                closed.type = EventType::MenuClosed;
                closed.caller = this;
                closed.related = event.related;
                closed.mouseX = 0;
                closed.mouseY = 0;
                if (mParent)
                    mParent->onEvent(closed);

                if (mCloseHandling == CloseHandling::Hide)
                {
                    setVisible(false);
                }
            }
            return false;

        case EventType::ElementFocused:
            if (event.caller == this && mParent)
                mParent->bringToFront(this);
            return true;

        case EventType::MousePressed:
            if (!mEnvironment->hasFocus(this))
                mEnvironment->setFocus(this);
            if (mParent)
                mParent->bringToFront(this);
            highlight(event.mouseX, event.mouseY, true);
            return true;

        case EventType::MouseReleased:
        {
            int result = sendClick(event.mouseX, event.mouseY);
            if ((result == 0 || result == 1) && mEnvironment->hasFocus(this))
                mEnvironment->removeFocus(this);
            return true;
        }

        case EventType::MouseMoved:
            if (mEnvironment->hasFocus(this))
            {
                int oldHighlighted = mHighlighted;
                highlight(event.mouseX, event.mouseY, true);
                if (mHighlighted < 0)
                    mHighlighted = oldHighlighted;
            }
            return true;

        case EventType::ElementLeft:
            // If a submenu is open, keep the parent item highlighted so the
            // menu doesn't visually collapse while the user is in the submenu.
            if (!hasOpenSubMenu())
                mHighlighted = -1;
            return true;

        default:
            break;
    }

    return Element::onEvent(event);
}

bool ContextMenu::highlight(int x, int y, bool canOpenSubMenu)
{
    if (!mEnabled)
        return false;

    // First see if the mouse is inside an open submenu.
    int openMenu = -1;
    for (int i = 0; i < static_cast<int>(mItems.size()); ++i)
    {
        if (mItems[i].enabled && mItems[i].subMenu && mItems[i].subMenu->isVisible())
        {
            openMenu = i;
            break;
        }
    }

    if (openMenu != -1)
    {
        if (mItems[openMenu].enabled && mItems[openMenu].subMenu->highlight(x, y, canOpenSubMenu))
        {
            mHighlighted = openMenu;
            return true;
        }
    }

    // Highlight an item inside this menu.
    for (int i = 0; i < static_cast<int>(mItems.size()); ++i)
    {
        if (!mItems[i].enabled || mItems[i].separator)
            continue;

        if (UI::isPointInside(getItemHighlightRect(mItems[i], mAbsoluteRect), x, y))
        {
            mHighlighted = i;

            // Open/close submenus accordingly.
            for (int j = 0; j < static_cast<int>(mItems.size()); ++j)
            {
                if (mItems[j].subMenu)
                {
                    if (j == i && canOpenSubMenu && mItems[j].enabled)
                        mItems[j].subMenu->setVisible(true);
                    else
                        mItems[j].subMenu->setVisible(false);
                }
            }
            return true;
        }
    }

    mHighlighted = openMenu;
    return false;
}

int ContextMenu::sendClick(int x, int y)
{
    // Delegate to an open submenu first.
    for (int i = 0; i < static_cast<int>(mItems.size()); ++i)
    {
        if (mItems[i].subMenu && mItems[i].subMenu->isVisible())
        {
            int result = mItems[i].subMenu->sendClick(x, y);
            if (result != 0)
                return result;
        }
    }

    if (UI::isPointInside(mAbsoluteRect, x, y) &&
        mHighlighted >= 0 && mHighlighted < static_cast<int>(mItems.size()))
    {
        const Item& item = mItems[mHighlighted];
        if (!item.enabled || item.separator || item.subMenu)
            return 2;

        onItemClicked(mHighlighted);
        return 1;
    }

    return 0;
}

void ContextMenu::onItemClicked(int index)
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return;

    Item& item = mItems[index];
    if (item.autoChecking)
        item.checked = !item.checked;

    Event evt;
    evt.type = EventType::MenuItemSelected;
    evt.caller = this;
    evt.mouseX = 0;
    evt.mouseY = 0;

    if (mParent)
        mParent->onEvent(evt);
    else if (mEnvironment)
        mEnvironment->onGuiEvent(evt);
}

void ContextMenu::recalculateSize()
{
    Skin* skin = mEnvironment ? mEnvironment->getSkin() : nullptr;
    Font* font = skin ? skin->getFont() : nullptr;
    const int fontSize = kDefaultFontSize;
    const int lineHeight = font ? font->getLineHeight(fontSize) : 16;

    int width = 100;
    int height = 3;

    for (Item& item : mItems)
    {
        if (item.separator)
        {
            item.width = 100;
            item.height = 10;
        }
        else
        {
            // 20px left (checked-mark column) + 24px right (submenu-arrow
            // clearance) - kept in sync with getItemRect()'s own margins.
            item.width = 44 + (font ? font->getTextWidth(
                mEnvironment->getBatchRenderer(), item.text, fontSize) : 0);
            item.height = lineHeight + 4;
            if (item.width > width)
                width = item.width;
        }

        item.pos = height;
        height += item.height;
    }

    height += 5;
    if (height < 10)
        height = 10;

    IntRect newRect = mRelativeRect;
    newRect.width = width;
    newRect.height = height;
    setRelativeRect(newRect);

    // Reposition submenus to the right of this menu.
    for (Item& item : mItems)
    {
        if (item.subMenu)
        {
            int subW = item.subMenu->getRelativeRect().width;
            int subH = item.subMenu->getRelativeRect().height;

            IntRect subRect;
            subRect.x = width - 5;
            subRect.y = item.pos;
            subRect.width = subW;
            subRect.height = subH;

            // If it would go off the right edge of the root, flip to the left.
            Element* root = mEnvironment ? mEnvironment->getRoot() : nullptr;
            if (root)
            {
                int absRight = rectLeft(mAbsoluteRect) + subRect.x + subRect.width;
                int rootRight = rectRight(root->getAbsoluteRect());
                if (absRight > rootRight)
                {
                    subRect.x = -subW;
                }
            }

            item.subMenu->setRelativeRect(subRect);
        }
    }
}

IntRect ContextMenu::getItemRect(const Item& item, const IntRect& absolute) const
{
    IntRect r = absolute;
    r.y += item.pos;
    r.height = item.height;
    // 20px left column for the checked-mark glyph, 24px right column for
    // the submenu arrow - matches the 44 extra pixels recalculateSize()
    // adds to item.width.
    r.x += 20;
    r.width -= 20 + 24;
    return r;
}

IntRect ContextMenu::getItemHighlightRect(const Item& item, const IntRect& absolute) const
{
    IntRect r = absolute;
    r.y += item.pos;
    r.height = item.height;
    r.x += 5;
    r.width -= 10;
    return r;
}

bool ContextMenu::hasOpenSubMenu() const
{
    for (const Item& item : mItems)
    {
        if (item.subMenu && item.subMenu->isVisible())
            return true;
    }
    return false;
}

void ContextMenu::closeAllSubMenus()
{
    for (Item& item : mItems)
    {
        if (item.subMenu)
            item.subMenu->setVisible(false);
    }
}

bool ContextMenu::isMyChild(Element* element) const
{
    while (element)
    {
        if (element == this)
            return true;
        element = element->getParent();
    }
    return false;
}

} // namespace UI
} // namespace Aurora
