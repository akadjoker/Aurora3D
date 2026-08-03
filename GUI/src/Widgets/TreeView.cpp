#include "Aurora/UI/Widgets/TreeView.h"
#include "Aurora/UI/Widgets/ScrollBar.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

namespace
{
const int kFontSize = 16;
const int kExpanderSize = 10;
const int kIconSize = 16;
const int kIconGap = 4;
const int kTextGap = 4;
}

TreeView::TreeView(Environment* env, Element* parent, int id, const IntRect& rect, bool drawBack)
    : Element(env, parent, id, rect)
    , mVisibleRowsDirty(true)
    , mSelected(-1)
    , mRowHeight(20)
    , mIndentWidth(16)
    , mDrawBack(drawBack)
    , mSelecting(false)
    , mScrollBar(nullptr)
    , mDragItem(-1)
    , mDragStartX(0)
    , mDragStartY(0)
    , mDragging(false)
    , mDropTargetRow(-1)
    , mDropPosition(DropPosition::Inside)
    , mLastMovedItem(-1)
{
    setType(ElementType::TreeView);

    Skin* skin = mEnvironment->getSkin();
    Font* font = skin ? skin->getFont() : nullptr;
    mRowHeight = font ? Max(font->getLineHeight(kFontSize) + 4, kIconSize + 4) : 20;

    int sbSize = skin ? skin->getSize(DefaultSize::ScrollBarSize) : 14;
    IntRect sbRect(mRelativeRect.width - sbSize, 0, sbSize, mRelativeRect.height);
    mScrollBar = mEnvironment->addScrollBar(sbRect, false, this);
    if (mScrollBar)
        mScrollBar->setSubElement(true);
}

// ---- item data ----

int TreeView::addItem(const std::string& text, int parentItem, unsigned int iconTextureId, void* userData)
{
    if (parentItem != -1 && !isValidItem(parentItem))
        return -1;

    TreeItem item;
    item.text = text;
    item.iconTextureId = iconTextureId;
    item.userData = userData;
    item.parent = parentItem;

    mItems.push_back(item);
    int handle = static_cast<int>(mItems.size()) - 1;

    if (parentItem == -1)
        mRootItems.push_back(handle);
    else
        mItems[parentItem].children.push_back(handle);

    mVisibleRowsDirty = true;
    return handle;
}

void TreeView::removeItem(int item)
{
    if (!isValidItem(item))
        return;

    // Recurse first so descendants are marked dead before we touch parent links.
    std::vector<int> children = mItems[item].children; // copy: recursion mutates mItems[item].children via the parent's own list below
    for (int child : children)
        removeItem(child);

    int parent = mItems[item].parent;
    if (parent == -1)
    {
        for (size_t i = 0; i < mRootItems.size(); ++i)
        {
            if (mRootItems[i] == item)
            {
                mRootItems.erase(mRootItems.begin() + i);
                break;
            }
        }
    }
    else
    {
        std::vector<int>& siblings = mItems[parent].children;
        for (size_t i = 0; i < siblings.size(); ++i)
        {
            if (siblings[i] == item)
            {
                siblings.erase(siblings.begin() + i);
                break;
            }
        }
    }

    mItems[item].alive = false;
    mItems[item].children.clear();
    if (mSelected == item)
        mSelected = -1;

    mVisibleRowsDirty = true;
}

void TreeView::clear()
{
    mItems.clear();
    mRootItems.clear();
    mVisibleRows.clear();
    mSelected = -1;
    mVisibleRowsDirty = true;
}

bool TreeView::isValidItem(int item) const
{
    return item >= 0 && item < static_cast<int>(mItems.size()) && mItems[item].alive;
}

const std::string& TreeView::getItemText(int item) const
{
    static const std::string empty;
    return isValidItem(item) ? mItems[item].text : empty;
}

void TreeView::setItemText(int item, const std::string& text)
{
    if (isValidItem(item))
        mItems[item].text = text;
}

unsigned int TreeView::getItemIcon(int item) const
{
    return isValidItem(item) ? mItems[item].iconTextureId : 0;
}

void TreeView::setItemIcon(int item, unsigned int textureId)
{
    if (isValidItem(item))
        mItems[item].iconTextureId = textureId;
}

void* TreeView::getItemUserData(int item) const
{
    return isValidItem(item) ? mItems[item].userData : nullptr;
}

void TreeView::setItemUserData(int item, void* userData)
{
    if (isValidItem(item))
        mItems[item].userData = userData;
}

int TreeView::getItemParent(int item) const
{
    return isValidItem(item) ? mItems[item].parent : -1;
}

const std::vector<int>& TreeView::getItemChildren(int item) const
{
    static const std::vector<int> empty;
    return isValidItem(item) ? mItems[item].children : empty;
}

bool TreeView::isExpanded(int item) const
{
    return isValidItem(item) ? mItems[item].expanded : false;
}

void TreeView::setExpanded(int item, bool expanded)
{
    if (!isValidItem(item) || mItems[item].expanded == expanded)
        return;
    mItems[item].expanded = expanded;
    mVisibleRowsDirty = true;
}

void TreeView::toggleExpanded(int item)
{
    if (isValidItem(item))
        setExpanded(item, !mItems[item].expanded);
}

void TreeView::setSelected(int item)
{
    if (item != -1 && !isValidItem(item))
        return;
    mSelected = item;
}

// ---- visible-row flattening ----

void TreeView::appendVisibleRows(int item, int depth)
{
    mVisibleRows.push_back({item, depth});
    if (!mItems[item].expanded)
        return;
    for (int child : mItems[item].children)
        appendVisibleRows(child, depth + 1);
}

void TreeView::rebuildVisibleRows()
{
    mVisibleRows.clear();
    for (int root : mRootItems)
        appendVisibleRows(root, 0);
    mVisibleRowsDirty = false;

    recalculateScroll();
}

void TreeView::recalculateScroll()
{
    if (!mScrollBar)
        return;

    // Re-fit the scrollbar's own rect to the current size first - it only
    // gets one at construction otherwise, so a resized TreeView would keep
    // the scrollbar at its old x/height (wrong width column, wrong reach).
    int sbSize = mScrollBar->getRelativeRect().width;
    mScrollBar->setRelativeRect(IntRect(mRelativeRect.width - sbSize, 0, sbSize, mRelativeRect.height));

    int totalHeight = static_cast<int>(mVisibleRows.size()) * mRowHeight;
    mScrollBar->setMax(Max(0, totalHeight - mRelativeRect.height));
    mScrollBar->setSmallStep(mRowHeight);
    mScrollBar->setLargeStep(2 * mRowHeight);
    mScrollBar->setVisible(totalHeight > mRelativeRect.height);
}

void TreeView::setRelativeRect(const IntRect& rect)
{
    Element::setRelativeRect(rect);
    // mVisibleRows is only rebuilt lazily (see mVisibleRowsDirty, resolved
    // in draw()/onEvent()) - addItem()/removeItem() etc. just mark it
    // dirty, so a resize right after one of those (before anything drew or
    // handled an event yet) would otherwise compute the scrollbar against
    // a stale, possibly-empty row list. rebuildVisibleRows() calls
    // recalculateScroll() itself once it's done, so only call it directly
    // when the rows are already current.
    if (mVisibleRowsDirty)
        rebuildVisibleRows();
    else
        recalculateScroll();
}

int TreeView::getRowAt(int x, int y) const
{
    (void)x;
    int localY = y - rectTop(mAbsoluteRect);
    int top = 1 - (mScrollBar ? mScrollBar->getPos() : 0);
    int row = (localY - top) / mRowHeight;
    if (row < 0 || row >= static_cast<int>(mVisibleRows.size()))
        return -1;
    return row;
}

IntRect TreeView::getExpanderRect(const IntRect& rowRect, int depth) const
{
    int x = rectLeft(rowRect) + depth * mIndentWidth;
    int y = rectTop(rowRect) + (rowRect.height - kExpanderSize) / 2;
    return IntRect(x, y, kExpanderSize, kExpanderSize);
}

IntRect TreeView::getRowRect(int visibleRowIndex) const
{
    int sbPos = mScrollBar ? mScrollBar->getPos() : 0;
    int rowY = rectTop(mAbsoluteRect) + 1 - sbPos + visibleRowIndex * mRowHeight;
    return IntRect(rectLeft(mAbsoluteRect), rowY, mAbsoluteRect.width, mRowHeight);
}

// ---- reparenting / drag ----

bool TreeView::isDescendantOrSelf(int item, int possibleAncestor) const
{
    while (item != -1)
    {
        if (item == possibleAncestor)
            return true;
        item = mItems[item].parent;
    }
    return false;
}

void TreeView::reparentItem(int item, int newParent, int insertRelativeTo, bool insertBefore)
{
    if (!isValidItem(item))
        return;
    if (newParent != -1 && !isValidItem(newParent))
        return;
    if (isDescendantOrSelf(newParent, item))
        return; // would make 'item' its own ancestor

    std::vector<int>& oldList = (mItems[item].parent == -1) ? mRootItems : mItems[mItems[item].parent].children;
    for (size_t i = 0; i < oldList.size(); ++i)
    {
        if (oldList[i] == item)
        {
            oldList.erase(oldList.begin() + i);
            break;
        }
    }

    mItems[item].parent = newParent;
    std::vector<int>& newList = (newParent == -1) ? mRootItems : mItems[newParent].children;

    int insertIndex = static_cast<int>(newList.size());
    if (insertRelativeTo != -1)
    {
        for (size_t i = 0; i < newList.size(); ++i)
        {
            if (newList[i] == insertRelativeTo)
            {
                insertIndex = insertBefore ? static_cast<int>(i) : static_cast<int>(i) + 1;
                break;
            }
        }
    }
    newList.insert(newList.begin() + insertIndex, item);

    mVisibleRowsDirty = true;
}

void TreeView::updateDragTarget(int x, int y)
{
    mDropTargetRow = -1;

    int row = getRowAt(x, y);
    if (row < 0)
        return;

    int targetItem = mVisibleRows[row].item;
    if (isDescendantOrSelf(targetItem, mDragItem))
        return; // dropping onto itself or its own descendant - reject

    IntRect rowRect = getRowRect(row);
    int localY = y - rectTop(rowRect);
    if (localY < rowRect.height / 3)
        mDropPosition = DropPosition::Before;
    else if (localY > (rowRect.height * 2) / 3)
        mDropPosition = DropPosition::After;
    else
        mDropPosition = DropPosition::Inside;

    mDropTargetRow = row;
}

void TreeView::performDrop()
{
    if (mDropTargetRow < 0 || mDragItem == -1)
        return;

    int targetItem = mVisibleRows[mDropTargetRow].item;

    if (mDropPosition == DropPosition::Inside)
    {
        reparentItem(mDragItem, targetItem);
        setExpanded(targetItem, true); // reveal the item where it was just dropped
    }
    else
    {
        reparentItem(mDragItem, mItems[targetItem].parent, targetItem,
                     mDropPosition == DropPosition::Before);
    }

    mLastMovedItem = mDragItem;
    mSelected = mDragItem;

    Event evt;
    evt.type = EventType::TreeItemMoved;
    evt.caller = this;
    if (mParent)
        mParent->onEvent(evt);
}

// ---- events ----

bool TreeView::onEvent(const Event& event)
{
    if (mVisibleRowsDirty)
        rebuildVisibleRows();

    switch (event.type)
    {
        case EventType::MouseWheel:
            if (mScrollBar)
                mScrollBar->setPos(mScrollBar->getPos() + (event.mouseWheel > 0 ? -1 : 1) * (-mRowHeight / 2));
            return true;

        case EventType::MousePressed:
            if (isPointInside(event.mouseX, event.mouseY))
            {
                mEnvironment->setFocus(this);
                mSelecting = true;
                mDragging = false;
                mDropTargetRow = -1;
                mDragStartX = event.mouseX;
                mDragStartY = event.mouseY;
                mDragItem = -1;

                int row = getRowAt(event.mouseX, event.mouseY);
                if (row >= 0)
                {
                    const VisibleRow& vr = mVisibleRows[row];
                    if (!mItems[vr.item].children.empty())
                    {
                        IntRect rowRect = getRowRect(row);
                        IntRect expanderRect = getExpanderRect(rowRect, vr.depth);
                        if (UI::isPointInside(expanderRect, event.mouseX, event.mouseY))
                        {
                            toggleExpanded(vr.item);
                            mSelecting = false;
                            return true;
                        }
                    }
                    // Not the expander - this press could turn into a drag.
                    mDragItem = vr.item;
                }
            }
            return true;

        case EventType::MouseMoved:
            if (mSelecting && mDragItem != -1)
            {
                if (!mDragging)
                {
                    int dx = event.mouseX - mDragStartX;
                    int dy = event.mouseY - mDragStartY;
                    const int kDragThreshold = 4;
                    if (dx * dx + dy * dy > kDragThreshold * kDragThreshold)
                        mDragging = true;
                }
                if (mDragging)
                    updateDragTarget(event.mouseX, event.mouseY);
            }
            return true;

        case EventType::MouseReleased:
            mSelecting = false;
            if (mDragging)
            {
                performDrop();
            }
            else if (isPointInside(event.mouseX, event.mouseY))
            {
                int row = getRowAt(event.mouseX, event.mouseY);
                if (row >= 0 && mSelected != mVisibleRows[row].item)
                {
                    mSelected = mVisibleRows[row].item;

                    Event evt;
                    evt.type = EventType::ListBoxChanged; // TreeView reuses ListBox's selection-changed event
                    evt.caller = this;
                    if (mParent)
                        mParent->onEvent(evt);
                }
            }
            mDragging = false;
            mDragItem = -1;
            mDropTargetRow = -1;
            return true;

        case EventType::ScrollBarChanged:
            if (event.caller == mScrollBar)
                return true;
            break;

        case EventType::ElementFocusLost:
            mSelecting = false;
            mDragging = false;
            mDragItem = -1;
            mDropTargetRow = -1;
            return true;

        default:
            break;
    }

    return Element::onEvent(event);
}

// ---- draw ----

void TreeView::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;

    if (mVisibleRowsDirty)
        rebuildVisibleRows();

    applyClip(batch);

    if (mDrawBack)
        skin->drawSunkenPane(skin->getColor(DefaultColor::Window), false, true, mAbsoluteRect, &mAbsoluteClippingRect);

    IntRect clip = mAbsoluteClippingRect;
    clip.x += 1;
    clip.y += 1;
    clip.width -= 2;
    clip.height -= 2;
    if (mScrollBar && mScrollBar->isVisible())
        clip.width -= mScrollBar->getAbsoluteRect().width;

    int sbPos = mScrollBar ? mScrollBar->getPos() : 0;
    int startY = rectTop(mAbsoluteRect) + 1 - sbPos;

    Color normalText = skin->getColor(DefaultColor::ButtonText);
    Color highlight = skin->getColor(DefaultColor::Highlight);
    Color highlightText = skin->getColor(DefaultColor::HighlightText);
    Font* font = skin->getFont();

    for (size_t i = 0; i < mVisibleRows.size(); ++i)
    {
        const VisibleRow& vr = mVisibleRows[i];
        const TreeItem& treeItem = mItems[vr.item];

        int rowY = startY + static_cast<int>(i) * mRowHeight;
        if (rowY + mRowHeight < clip.y || rowY > rectBottom(clip))
            continue;

        IntRect rowRect(clip.x, rowY, clip.width, mRowHeight);
        bool selected = (vr.item == mSelected);
        if (selected)
            skin->draw2DRectangle(highlight, rowRect, &clip);

        int x = rectLeft(rowRect) + vr.depth * mIndentWidth;

        if (!treeItem.children.empty())
        {
            IntRect expanderRect = getExpanderRect(rowRect, vr.depth);
            Color arrowColor = selected ? highlightText : normalText;
            batch->SetColor(arrowColor.r, arrowColor.g, arrowColor.b, arrowColor.a);

            float ex = static_cast<float>(rectLeft(expanderRect));
            float ey = static_cast<float>(rectTop(expanderRect));
            float es = static_cast<float>(kExpanderSize);
            if (treeItem.expanded)
            {
                // Down-pointing triangle (expanded).
                batch->DrawTriangle(ex, ey, ex + es, ey, ex + es * 0.5f, ey + es);
            }
            else
            {
                // Right-pointing triangle (collapsed) - same shape as the
                // ContextMenu submenu chevron.
                batch->DrawTriangle(ex, ey, ex, ey + es, ex + es * 0.75f, ey + es * 0.5f);
            }
        }
        x += kExpanderSize + kIconGap;

        if (treeItem.iconTextureId != 0)
        {
            batch->SetColor(static_cast<unsigned char>(255), static_cast<unsigned char>(255),
                            static_cast<unsigned char>(255), static_cast<unsigned char>(255));
            int iconY = rectTop(rowRect) + (rowRect.height - kIconSize) / 2;
            batch->DrawTexture(treeItem.iconTextureId, static_cast<float>(x), static_cast<float>(iconY),
                               static_cast<float>(kIconSize), static_cast<float>(kIconSize));
            x += kIconSize + kIconGap;
        }

        if (font && !treeItem.text.empty())
        {
            int textY = rectTop(rowRect) + (rowRect.height - font->getLineHeight(kFontSize)) / 2;
            font->drawText(batch, treeItem.text, x + kTextGap, textY, kFontSize,
                           selected ? highlightText : normalText);
        }

        // Drop indicator for an in-progress drag: a line above/below the
        // row for Before/After, or an outline around it for Inside
        // (becomes-a-child-of).
        if (mDragging && static_cast<int>(i) == mDropTargetRow)
        {
            Color accent = skin->getColor(DefaultColor::ActiveBorder);
            const int indentX = rectLeft(rowRect) + vr.depth * mIndentWidth;
            if (mDropPosition == DropPosition::Before)
                skin->draw2DRectangle(accent, IntRect(indentX, rectTop(rowRect), rectRight(rowRect) - indentX, 2), &clip);
            else if (mDropPosition == DropPosition::After)
                skin->draw2DRectangle(accent, IntRect(indentX, rectBottom(rowRect) - 2, rectRight(rowRect) - indentX, 2), &clip);
            else
            {
                skin->draw2DRectangle(accent, IntRect(rowRect.x, rowRect.y, rowRect.width, 2), &clip);
                skin->draw2DRectangle(accent, IntRect(rowRect.x, rectBottom(rowRect) - 2, rowRect.width, 2), &clip);
                skin->draw2DRectangle(accent, IntRect(rowRect.x, rowRect.y, 2, rowRect.height), &clip);
                skin->draw2DRectangle(accent, IntRect(rectRight(rowRect) - 2, rowRect.y, 2, rowRect.height), &clip);
            }
        }
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
