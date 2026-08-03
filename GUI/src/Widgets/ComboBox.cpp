#include "Aurora/UI/Widgets/ComboBox.h"
#include "Aurora/UI/Widgets/Button.h"
#include "Aurora/UI/Widgets/ListBox.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"
#include <algorithm>

namespace Aurora
{
namespace UI
{

ComboBox::ComboBox(Environment* env, Element* parent, int id, const IntRect& rect)
    : Element(env, parent, id, rect)
    , mSelected(-1)
    , mMaxSelectionRows(5)
    , mListButton(nullptr)
    , mListBox(nullptr)
{
    setType(ElementType::ComboBox);
    int btnWidth = mRelativeRect.height;
    mListButton = mEnvironment->addButton(IntRect(0, 0, btnWidth, mRelativeRect.height), this, ListButtonId, "v");
    if (mListButton)
        mListButton->setSubElement(true);

    layoutListButton();
    updateAbsolutePosition();
}

void ComboBox::setRelativeRect(const IntRect& rect)
{
    Element::setRelativeRect(rect);
    layoutListButton();
}

void ComboBox::layoutListButton()
{
    if (!mListButton)
        return;
    int btnWidth = mRelativeRect.height;
    mListButton->setRelativeRect(IntRect(mRelativeRect.width - btnWidth, 0, btnWidth, mRelativeRect.height));
}

int ComboBox::addItem(const std::string& text)
{
    mItems.push_back(text);
    if (mSelected == -1)
        setSelected(0);
    return static_cast<int>(mItems.size()) - 1;
}

void ComboBox::removeItem(int index)
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return;
    mItems.erase(mItems.begin() + index);
    if (mSelected == index)
        mSelected = mItems.empty() ? -1 : 0;
    else if (mSelected > index)
        --mSelected;
}

void ComboBox::clear()
{
    mItems.clear();
    mSelected = -1;
    if (mListBox)
        closeMenu();
}

const std::string& ComboBox::getItem(int index) const
{
    static const std::string empty;
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return empty;
    return mItems[index];
}

void ComboBox::setSelected(int index)
{
    if (index < -1 || index >= static_cast<int>(mItems.size()))
        return;
    mSelected = index;
}

void ComboBox::openCloseMenu()
{
    if (mListBox)
    {
        closeMenu();
        return;
    }

    if (mItems.empty())
        return;

    Skin* skin = mEnvironment->getSkin();
    Font* font = skin ? skin->getFont() : nullptr;
    int itemHeight = font ? font->getLineHeight(16) + 4 : 20;
    int visibleRows = std::min(static_cast<int>(mItems.size()), mMaxSelectionRows);
    int dropdownHeight = visibleRows * itemHeight;

    int screenH = mEnvironment->getRoot()->getAbsoluteRect().height;
    int absY = rectTop(mAbsoluteRect);
    int belowY = absY + mAbsoluteRect.height;
    bool openAbove = (belowY + dropdownHeight > screenH) && (absY - dropdownHeight >= 0);

    IntRect listRect;
    listRect.x = 0;
    listRect.y = openAbove ? -dropdownHeight : mRelativeRect.height;
    listRect.width = mRelativeRect.width;
    listRect.height = dropdownHeight;

    mListBox = mEnvironment->addListBox(listRect, this, -1, true);
    if (!mListBox)
        return;

    // The dropdown is a CHILD of this ComboBox (so it moves/clips with it),
    // not a root-level element - drawing on top of everything else needs
    // this ComboBox itself raised above whatever sibling widgets share its
    // parent (e.g. other buttons in the same Window added after it), or
    // the whole subtree - dropdown included - draws underneath them.
    if (mParent)
        mParent->bringToFront(this);

    mListBox->setNotClipped(true);
    mListBox->setSubElement(true);
    for (size_t i = 0; i < mItems.size(); ++i)
        mListBox->addItem(mItems[i]);
    mListBox->setSelected(mSelected >= 0 ? mSelected : 0);

    mOpening = true;
    mEnvironment->setFocus(mListBox);
    mOpening = false;
}

void ComboBox::closeMenu()
{
    if (!mListBox)
        return;

    ListBox* toDelete = mListBox;
    mListBox = nullptr; // clear first: any reentrant FocusLost this triggers must see "already closed", not close it again

    if (mSelected >= 0 && mSelected < static_cast<int>(mItems.size()))
        mSelected = toDelete->getSelected();

 
    mEnvironment->removeFocus(toDelete);

    toDelete->setVisible(false);
    removeChild(toDelete);
    delete toDelete;

    mEnvironment->setFocus(this);
}

void ComboBox::sendSelectionChanged()
{
    Event evt;
    evt.type = EventType::ComboBoxChanged;
    evt.caller = this;
    evt.mouseX = 0;
    evt.mouseY = 0;

    if (mParent)
        mParent->onEvent(evt);
}

bool ComboBox::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::ElementFocused:
            return true;

        case EventType::ElementFocusLost:
            if (mListBox && !mOpening)
                closeMenu();
            return true;

        case EventType::MouseWheel:
        {
            if (mItems.empty())
                return true;
            int oldSelected = mSelected;
            if (event.mouseWheel > 0 && mSelected > 0)
                --mSelected;
            else if (event.mouseWheel < 0 && mSelected < static_cast<int>(mItems.size()) - 1)
                ++mSelected;
            if (mSelected != oldSelected)
                sendSelectionChanged();
            return true;
        }

        case EventType::MousePressed:
        case EventType::MouseReleased:
        {
            if (mListBox && mListBox->isPointInside(event.mouseX, event.mouseY))
            {
                // Let the listbox handle it.
                return false;
            }

            if (isPointInside(event.mouseX, event.mouseY))
            {
                if (event.type == EventType::MousePressed)
                    mEnvironment->setFocus(this);
                return true;
            }

            // Click outside closes the dropdown.
            if (mListBox)
                closeMenu();
            return false;
        }

        case EventType::ButtonClicked:
            if (event.caller == mListButton)
            {
                openCloseMenu();
                return true;
            }
            break;

        case EventType::ListBoxChanged:
        case EventType::ListBoxSelectedAgain:
            if (event.caller == mListBox)
            {
                mSelected = mListBox->getSelected();
                closeMenu();
                sendSelectionChanged();
                return true;
            }
            break;

        case EventType::KeyPressed:
        {
            if (mItems.empty())
                return true;

            int oldSelected = mSelected;
            if (event.keyCode == 264) // KEY_DOWN
            {
                if (mSelected < static_cast<int>(mItems.size()) - 1)
                    ++mSelected;
            }
            else if (event.keyCode == 265) // KEY_UP
            {
                if (mSelected > 0)
                    --mSelected;
            }
            else if (event.keyCode == 257 || event.keyCode == 32) // KEY_ENTER or KEY_SPACE
            {
                openCloseMenu();
                return true;
            }

            if (mSelected != oldSelected)
                sendSelectionChanged();
            return true;
        }

        default:
            break;
    }

    return Element::onEvent(event);
}

void ComboBox::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    bool focused = mEnvironment->getFocus() == this ||
                   (mListBox && mEnvironment->getFocus() == mListBox);

 
    Color paneColor = focused ? skin->getColor(DefaultColor::Highlight)
                              : skin->getColor(DefaultColor::Face);
    skin->drawSunkenPane(paneColor, true, true,
                          mAbsoluteRect, &mAbsoluteClippingRect);

    // Draw selected text with a small offset.
    if (mSelected >= 0 && mSelected < static_cast<int>(mItems.size()))
    {
        Color textColor = focused ? skin->getColor(DefaultColor::HighlightText)
                                  : skin->getColor(DefaultColor::ButtonText);
        Font* font = skin->getFont();
        int textY = rectTop(mAbsoluteRect) +
                    (mAbsoluteRect.height - font->getLineHeight(kDefaultFontSize)) / 2;
        // Leaves room for the dropdown button (mAbsoluteRect.height wide) on
        // the right regardless of alignment, so Right/Center never draw
        // under it.
        int usableWidth = mAbsoluteRect.width - mAbsoluteRect.height - 4;
        int textWidth = font->getTextWidth(batch, mItems[mSelected], kDefaultFontSize);
        int textX = alignTextX(rectLeft(mAbsoluteRect) + 4, usableWidth, textWidth, mTextAlign);
        font->drawText(batch, mItems[mSelected], textX, textY, kDefaultFontSize, textColor);
    }

    // Draw children: the dropdown arrow button and open listbox.
    Element::draw();
}

} // namespace UI
} // namespace Aurora
