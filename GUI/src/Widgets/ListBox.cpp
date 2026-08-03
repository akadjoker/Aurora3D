#include "Aurora/UI/Widgets/ListBox.h"
#include "Aurora/UI/Widgets/ScrollBar.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

// Key codes matching Aurora::Platform::Input.h so the UI layer stays independent.
static const int UI_KEY_DOWN    = 264;
static const int UI_KEY_UP      = 265;
static const int UI_KEY_HOME    = 268;
static const int UI_KEY_END     = 269;
static const int UI_KEY_ENTER   = 257;
static const int UI_KEY_SPACE   = 32;

namespace Aurora
{
namespace UI
{

ListBox::ListBox(Environment* env, Element* parent, int id, const IntRect& rect,
                 bool clip, bool drawBack)
    : Element(env, parent, id, rect)
    , mSelected(-1)
    , mItemHeight(16)
    , mItemHeightOverride(0)
    , mTotalItemHeight(0)
    , mSelecting(false)
    , mClip(clip)
    , mDrawBack(drawBack)
    , mScrollBar(nullptr)
    , mLastClickTime(0)
    , mLastClickIndex(-1)
{
    setType(ElementType::ListBox);
    recalculateItemHeight();
}

void ListBox::setRelativeRect(const IntRect& rect)
{
    Element::setRelativeRect(rect);
    recalculateItemHeight(); // re-fits the scrollbar's rect + max/visibility to the new size
    recalculateScrollPos();
}

void ListBox::recalculateItemHeight()
{
    Skin* skin = mEnvironment->getSkin();
    Font* font = skin ? skin->getFont() : nullptr;

    if (mItemHeightOverride > 0)
        mItemHeight = mItemHeightOverride;
    else if (font)
        mItemHeight = font->getLineHeight(16) + 4;
    else
        mItemHeight = 20;

    mTotalItemHeight = mItemHeight * static_cast<int>(mItems.size());

    if (!mScrollBar)
    {
        int sbSize = skin ? skin->getSize(DefaultSize::ScrollBarSize) : 14;
        IntRect sbRect;
        sbRect.x = mRelativeRect.width - sbSize;
        sbRect.y = 0;
        sbRect.width = sbSize;
        sbRect.height = mRelativeRect.height;
        mScrollBar = mEnvironment->addScrollBar(sbRect, false, this);
        if (mScrollBar)
            mScrollBar->setSubElement(true);
    }
    else
    {
        int sbSize = mScrollBar->getAbsoluteRect().width;
        IntRect sbRect;
        sbRect.x = mRelativeRect.width - sbSize;
        sbRect.y = 0;
        sbRect.width = sbSize;
        sbRect.height = mRelativeRect.height;
        mScrollBar->setRelativeRect(sbRect);
    }

    if (mScrollBar)
    {
        mScrollBar->setMax(Max(0, mTotalItemHeight - mRelativeRect.height));
        mScrollBar->setSmallStep(mItemHeight);
        mScrollBar->setLargeStep(2 * mItemHeight);
        mScrollBar->setVisible(mTotalItemHeight > mRelativeRect.height);
    }
}

void ListBox::recalculateScrollPos()
{
    if (!mScrollBar || mSelected < 0)
        return;

    int selPos = mSelected * mItemHeight - mScrollBar->getPos();
    if (selPos < 0)
        mScrollBar->setPos(mScrollBar->getPos() + selPos);
    else if (selPos > mRelativeRect.height - mItemHeight)
        mScrollBar->setPos(mScrollBar->getPos() + (selPos - (mRelativeRect.height - mItemHeight)));
}

int ListBox::getItemAt(int x, int y) const
{
    (void)x;
    int localY = y - rectTop(mAbsoluteRect);
    int top = 1 - mScrollBar->getPos();
    int index = (localY - top) / mItemHeight;
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return -1;
    return index;
}

void ListBox::selectNew(int index, bool onlyHover)
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return;

    mSelected = index;
    recalculateScrollPos();

    if (onlyHover)
        return;

    // A second real click on the same item within ~500ms counts as
    // "select again" (double-click) — same window Irrlicht's CGUIListBox
    // uses. Without this, clicking an already-selected row again did
    // nothing at all, which is why double-click-to-enter-a-folder in
    // FileOpenDialog wasn't working.
    double now = nowMs();
    bool selectedAgain = (index == mLastClickIndex) && (now - mLastClickTime) < 500.0;

    mLastClickTime = now;
    mLastClickIndex = index;

    notifyChanged(selectedAgain);
}

void ListBox::notifyChanged(bool selectedAgain)
{
    Event evt;
    evt.type = selectedAgain ? EventType::ListBoxSelectedAgain : EventType::ListBoxChanged;
    evt.caller = this;
    evt.mouseX = 0;
    evt.mouseY = 0;

    if (mParent)
        mParent->onEvent(evt);
}

int ListBox::addItem(const std::string& text)
{
    ListItem item;
    item.text = text;
    mItems.push_back(item);
    recalculateItemHeight();
    return static_cast<int>(mItems.size()) - 1;
}

void ListBox::removeItem(int index)
{
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return;
    mItems.erase(mItems.begin() + index);
    if (mSelected == index)
        mSelected = -1;
    else if (mSelected > index)
        --mSelected;
    recalculateItemHeight();
}

void ListBox::clear()
{
    mItems.clear();
    mSelected = -1;
    recalculateItemHeight();
}

const std::string& ListBox::getItemText(int index) const
{
    static const std::string empty;
    if (index < 0 || index >= static_cast<int>(mItems.size()))
        return empty;
    return mItems[index].text;
}

void ListBox::setSelected(int index)
{
    if (index < -1 || index >= static_cast<int>(mItems.size()))
        return;
    mSelected = index;
    recalculateScrollPos();
}

bool ListBox::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::MouseWheel:
            if (mScrollBar)
                mScrollBar->setPos(mScrollBar->getPos() + (event.mouseWheel > 0 ? -1 : 1) * (-mItemHeight / 2));
            return true;

        case EventType::MousePressed:
            if (isPointInside(event.mouseX, event.mouseY))
            {
                mEnvironment->setFocus(this);
                mSelecting = true;
            }
            return true;

        case EventType::MouseReleased:
            mSelecting = false;
            if (isPointInside(event.mouseX, event.mouseY))
                selectNew(getItemAt(event.mouseX, event.mouseY), false);
            return true;

        case EventType::MouseMoved:
            if (mSelecting)
                selectNew(getItemAt(event.mouseX, event.mouseY), true);
            return true;

        case EventType::KeyPressed:
        {
            int oldSelected = mSelected;
            if (event.keyCode == UI_KEY_DOWN && mSelected < static_cast<int>(mItems.size()) - 1)
                ++mSelected;
            else if (event.keyCode == UI_KEY_UP && mSelected > 0)
                --mSelected;
            else if (event.keyCode == UI_KEY_HOME)
                mSelected = mItems.empty() ? -1 : 0;
            else if (event.keyCode == UI_KEY_END)
                mSelected = mItems.empty() ? -1 : static_cast<int>(mItems.size()) - 1;

            if (mSelected != oldSelected)
            {
                recalculateScrollPos();
                notifyChanged(false);
            }
            return true;
        }

        case EventType::KeyReleased:
            if (event.keyCode == UI_KEY_ENTER || event.keyCode == UI_KEY_SPACE)
            {
                if (mSelected >= 0)
                    notifyChanged(true);
            }
            return true;

        case EventType::ElementFocusLost:
            mSelecting = false;
            return true;

        case EventType::ScrollBarChanged:
            if (event.caller == mScrollBar)
                return true;
            break;

        default:
            break;
    }

    return Element::onEvent(event);
}

void ListBox::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    // Background
    if (mDrawBack)
        skin->drawSunkenPane(skin->getColor(DefaultColor::Window), false, true, mAbsoluteRect, &mAbsoluteClippingRect);

    // Client clip area inside the borders.
    IntRect clip = mAbsoluteClippingRect;
    clip.x += 1;
    clip.y += 1;
    clip.width -= 2;
    clip.height -= 2;
    if (mScrollBar && mScrollBar->isVisible())
        clip.width -= mScrollBar->getAbsoluteRect().width;

    int sbPos = mScrollBar ? mScrollBar->getPos() : 0;
    int startY = rectTop(mAbsoluteRect) + 1 - sbPos;
    int startX = rectLeft(mAbsoluteRect) + 4;

    Color normalText = skin->getColor(DefaultColor::ButtonText);
    Color highlight = skin->getColor(DefaultColor::Highlight);
    Color highlightText = skin->getColor(DefaultColor::HighlightText);

    Font* font = skin->getFont();

    for (size_t i = 0; i < mItems.size(); ++i)
    {
        int itemY = startY + static_cast<int>(i) * mItemHeight;
        if (itemY + mItemHeight < clip.y || itemY > rectBottom(clip))
            continue;

        IntRect itemRect;
        setRect(itemRect, clip.x, itemY, clip.width, mItemHeight);

        if (static_cast<int>(i) == mSelected)
        {
            skin->draw2DRectangle(highlight, itemRect, &clip);
            font->drawText(batch, mItems[i].text, startX, itemY + 2, kDefaultFontSize, highlightText);
        }
        else
        {
            font->drawText(batch, mItems[i].text, startX, itemY + 2, kDefaultFontSize, normalText);
        }
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
