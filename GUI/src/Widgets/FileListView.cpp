#include "Aurora/UI/Widgets/FileListView.h"
#include "Aurora/UI/Widgets/ScrollBar.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"
#include <algorithm>
#include <cstdio>

namespace
{
 
    void wrapIconLabel(Aurora::UI::Font* font, Aurora::BatchRenderer* batch, const std::string& name,
                       int maxWidth, int fontSize, std::string& line1, std::string& line2)
    {
        line1.clear();
        line2.clear();

        if (font->getTextWidth(batch, name, fontSize) <= maxWidth)
        {
            line1 = name;
            return;
        }

        size_t split = name.size();
        for (size_t n = name.size(); n > 0; --n)
        {
            if (font->getTextWidth(batch, name.substr(0, n), fontSize) <= maxWidth)
            {
                split = n;
                break;
            }
        }
        line1 = name.substr(0, split);
        std::string rest = name.substr(split);

        if (font->getTextWidth(batch, rest, fontSize) <= maxWidth)
        {
            line2 = rest;
            return;
        }

        size_t fit = 0;
        for (size_t n = rest.size(); n > 0; --n)
        {
            if (font->getTextWidth(batch, rest.substr(0, n) + "...", fontSize) <= maxWidth)
            {
                fit = n;
                break;
            }
        }
        line2 = rest.substr(0, fit) + "...";
    }
}

static const int UI_KEY_LEFT  = 263;
static const int UI_KEY_RIGHT = 262;
static const int UI_KEY_DOWN  = 264;
static const int UI_KEY_UP    = 265;
static const int UI_KEY_HOME  = 268;
static const int UI_KEY_END   = 269;
static const int UI_KEY_ENTER = 257;
static const int UI_KEY_SPACE = 32;

namespace Aurora
{
namespace UI
{

FileListView::FileListView(Environment* env, Element* parent, int id, const IntRect& rect, bool drawBack)
    : Element(env, parent, id, rect)
    , mViewMode(ViewMode::List)
    , mSortColumn(SortColumn::Name)
    , mSortAscending(true)
    , mSelected(-1)
    , mSelecting(false)
    , mDrawBack(drawBack)
    , mItemHeight(16)
    , mHeaderHeight(16)
    , mIconCellW(76)
    , mIconCellH(104)
    , mColumnsPerRow(1)
    , mScrollBar(nullptr)
    , mLastClickTime(0)
    , mLastClickIndex(-1)
{
    setType(ElementType::FileListView);
    recalcLayout();
}

void FileListView::setEntries(std::vector<FileEntry> entries)
{
    mEntries = std::move(entries);
    mSelected = -1;
    sortEntries();
    recalcLayout();
}

void FileListView::clear()
{
    mEntries.clear();
    mSelected = -1;
    recalcLayout();
}

void FileListView::setViewMode(ViewMode mode)
{
    if (mViewMode == mode)
        return;
    mViewMode = mode;
    if (mScrollBar)
        mScrollBar->setPos(0);
    recalcLayout();
}

void FileListView::setSortColumn(SortColumn column)
{
    if (mSortColumn == column)
        mSortAscending = !mSortAscending;
    else
    {
        mSortColumn = column;
        mSortAscending = true;
    }
    sortEntries();
}

void FileListView::sortEntries()
{
    std::stable_sort(mEntries.begin(), mEntries.end(), [this](const FileEntry& a, const FileEntry& b)
    {
        if (a.isDirectory != b.isDirectory)
            return a.isDirectory;

        bool aLess = false, bLess = false;
        switch (mSortColumn)
        {
            case SortColumn::Name:
                aLess = a.name < b.name;
                bLess = b.name < a.name;
                break;
            case SortColumn::Size:
                aLess = a.size < b.size;
                bLess = b.size < a.size;
                break;
            case SortColumn::Modified:
                aLess = a.modifiedTime < b.modifiedTime;
                bLess = b.modifiedTime < a.modifiedTime;
                break;
        }
        return mSortAscending ? aLess : bLess;
    });
}

void FileListView::recalcLayout()
{
    Skin* skin = mEnvironment->getSkin();
    Font* font = skin ? skin->getFont() : nullptr;

    mItemHeight = font ? font->getLineHeight(16) + 4 : 20;
    mHeaderHeight = mItemHeight;

    int sbSize = skin ? skin->getSize(DefaultSize::ScrollBarSize) : 14;

    if (!mScrollBar)
    {
        IntRect sbRect(mRelativeRect.width - sbSize, 0, sbSize, mRelativeRect.height);
        mScrollBar = mEnvironment->addScrollBar(sbRect, false, this);
        if (mScrollBar)
            mScrollBar->setSubElement(true);
    }
    else
    {
        IntRect sbRect(mRelativeRect.width - sbSize, 0, sbSize, mRelativeRect.height);
        mScrollBar->setRelativeRect(sbRect);
    }

    int contentWidth = mRelativeRect.width - sbSize;
    mColumnsPerRow = Max(1, contentWidth / mIconCellW);

    int total = 0;
    if (mViewMode == ViewMode::Icons)
    {
        int rows = (static_cast<int>(mEntries.size()) + mColumnsPerRow - 1) / mColumnsPerRow;
        total = rows * mIconCellH;
    }
    else
    {
        int headerOffset = (mViewMode == ViewMode::Details) ? mHeaderHeight : 0;
        total = headerOffset + static_cast<int>(mEntries.size()) * mItemHeight;
    }

    if (mScrollBar)
    {
        int rowSize = (mViewMode == ViewMode::Icons) ? mIconCellH : mItemHeight;
        int viewH = mRelativeRect.height;
        mScrollBar->setMax(Max(0, total - viewH));
        mScrollBar->setSmallStep(rowSize);
        mScrollBar->setLargeStep(2 * rowSize);
        mScrollBar->setVisible(total > viewH);
    }
}

void FileListView::recalculateScrollPos()
{
    if (!mScrollBar || mSelected < 0)
        return;

    int itemsPerRow = (mViewMode == ViewMode::Icons) ? mColumnsPerRow : 1;
    int rowHeight = (mViewMode == ViewMode::Icons) ? mIconCellH : mItemHeight;
    int headerOffset = (mViewMode == ViewMode::Details) ? mHeaderHeight : 0;
    int row = mSelected / itemsPerRow;

    int rowY = row * rowHeight - mScrollBar->getPos();
    int viewH = mRelativeRect.height - headerOffset;
    if (rowY < 0)
        mScrollBar->setPos(mScrollBar->getPos() + rowY);
    else if (rowY > viewH - rowHeight)
        mScrollBar->setPos(mScrollBar->getPos() + (rowY - (viewH - rowHeight)));
}

int FileListView::getEntryAt(int x, int y) const
{
    int sbPos = mScrollBar ? mScrollBar->getPos() : 0;

    if (mViewMode == ViewMode::Icons)
    {
        int startY = rectTop(mAbsoluteRect) + 1 - sbPos;
        int startX = rectLeft(mAbsoluteRect) + 1;
        if (x < startX || y < startY)
            return -1;
        int col = (x - startX) / mIconCellW;
        int row = (y - startY) / mIconCellH;
        if (col < 0 || col >= mColumnsPerRow || row < 0)
            return -1;
        int idx = row * mColumnsPerRow + col;
        if (idx < 0 || idx >= static_cast<int>(mEntries.size()))
            return -1;
        return idx;
    }

    int headerOffset = (mViewMode == ViewMode::Details) ? mHeaderHeight : 0;
    int startY = rectTop(mAbsoluteRect) + 1 + headerOffset - sbPos;
    // (y - startY) can be negative here (header/above-content clicks); C++
    // integer division truncates toward zero, not floor, so e.g. -3/20 == 0,
    // not -1 — without this early-out, any header click resolved to row 0.
    if (y < startY)
        return -1;
    int idx = (y - startY) / mItemHeight;
    if (idx < 0 || idx >= static_cast<int>(mEntries.size()))
        return -1;
    return idx;
}

int FileListView::getHeaderColumnAt(int x, int y) const
{
    if (mViewMode != ViewMode::Details)
        return -1;

    int headerY = rectTop(mAbsoluteRect) + 1;
    if (y < headerY || y >= headerY + mHeaderHeight)
        return -1;

    int sbW = (mScrollBar && mScrollBar->isVisible()) ? mScrollBar->getAbsoluteRect().width : 0;
    int clipWidth = mAbsoluteRect.width - 2 - sbW;
    const int sizeColW = 90, modColW = 150;
    int nameColW = Max(40, clipWidth - sizeColW - modColW);

    int localX = x - (rectLeft(mAbsoluteRect) + 1);
    if (localX < nameColW)
        return 0;
    if (localX < nameColW + sizeColW)
        return 1;
    if (localX < nameColW + sizeColW + modColW)
        return 2;
    return -1;
}

void FileListView::selectNew(int index, bool onlyHover)
{
    if (index < 0 || index >= static_cast<int>(mEntries.size()))
        return;

    mSelected = index;
    recalculateScrollPos();

    if (onlyHover)
        return;

    double now = nowMs();
    bool selectedAgain = (index == mLastClickIndex) && (now - mLastClickTime) < 500.0;
    mLastClickTime = now;
    mLastClickIndex = index;

    notifyChanged(selectedAgain);
}

void FileListView::notifyChanged(bool selectedAgain)
{
    Event evt;
    evt.type = selectedAgain ? EventType::ListBoxSelectedAgain : EventType::ListBoxChanged;
    evt.caller = this;
    if (mParent)
        mParent->onEvent(evt);
}

void FileListView::setSelected(int index)
{
    if (index < -1 || index >= static_cast<int>(mEntries.size()))
        return;
    mSelected = index;
    recalculateScrollPos();
}

const FileListView::FileEntry* FileListView::getEntry(int index) const
{
    if (index < 0 || index >= static_cast<int>(mEntries.size()))
        return nullptr;
    return &mEntries[index];
}

std::string FileListView::formatSize(uint64 bytes) const
{
    static const char* units[] = { "B", "KB", "MB", "GB", "TB" };
    double v = static_cast<double>(bytes);
    int u = 0;
    while (v >= 1024.0 && u < 4)
    {
        v /= 1024.0;
        ++u;
    }
    char buf[32];
    if (u == 0)
        snprintf(buf, sizeof(buf), "%llu B", static_cast<unsigned long long>(bytes));
    else
        snprintf(buf, sizeof(buf), "%.1f %s", v, units[u]);
    return buf;
}

std::string FileListView::formatTime(int64 unixTime) const
{
    if (unixTime <= 0)
        return "";
    time_t t = static_cast<time_t>(unixTime);
    struct tm* lt = localtime(&t);
    if (!lt)
        return "";
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", lt);
    return buf;
}

void FileListView::drawFolderIcon(BatchRenderer* batch, float x, float y, float size)
{
    batch->SetColor((unsigned char)235, (unsigned char)185, (unsigned char)70, (unsigned char)255);
    batch->DrawRect(x, y + size * 0.12f, size * 0.55f, size * 0.16f, true);
    batch->DrawRect(x, y + size * 0.24f, size, size * 0.62f, true);

    batch->SetColor((unsigned char)160, (unsigned char)120, (unsigned char)30, (unsigned char)255);
    batch->DrawRect(x, y + size * 0.24f, size, size * 0.62f, false);
}

void FileListView::drawFileIcon(BatchRenderer* batch, float x, float y, float size)
{
    float w = size * 0.78f;
    float h = size;
    float fold = size * 0.24f;

    batch->SetColor((unsigned char)250, (unsigned char)250, (unsigned char)250, (unsigned char)255);
    batch->DrawRect(x, y, w, h, true);

    batch->SetColor((unsigned char)205, (unsigned char)205, (unsigned char)205, (unsigned char)255);
    batch->DrawTriangle(x + w - fold, y, x + w, y, x + w, y + fold);

    batch->SetColor((unsigned char)140, (unsigned char)140, (unsigned char)140, (unsigned char)255);
    batch->DrawRect(x, y, w, h, false);
    batch->DrawLine(x + w - fold, y, x + w - fold, y + fold);
    batch->DrawLine(x + w - fold, y + fold, x + w, y + fold);

    batch->SetColor((unsigned char)190, (unsigned char)190, (unsigned char)190, (unsigned char)255);
    batch->DrawLine(x + w * 0.18f, y + h * 0.45f, x + w * 0.82f, y + h * 0.45f);
    batch->DrawLine(x + w * 0.18f, y + h * 0.62f, x + w * 0.82f, y + h * 0.62f);
    batch->DrawLine(x + w * 0.18f, y + h * 0.79f, x + w * 0.6f, y + h * 0.79f);
}

void FileListView::drawList(Skin* skin, BatchRenderer* batch)
{
    IntRect clip = mAbsoluteClippingRect;
    clip.x += 1; clip.y += 1; clip.width -= 2; clip.height -= 2;
    if (mScrollBar && mScrollBar->isVisible())
        clip.width -= mScrollBar->getAbsoluteRect().width;

    int sbPos = mScrollBar ? mScrollBar->getPos() : 0;
    int startY = rectTop(mAbsoluteRect) + 1 - sbPos;
    int iconX = rectLeft(mAbsoluteRect) + 4;
    int textX = iconX + mItemHeight;

    Color normalText = skin->getColor(DefaultColor::ButtonText);
    Color highlight = skin->getColor(DefaultColor::Highlight);
    Color highlightText = skin->getColor(DefaultColor::HighlightText);
    Font* font = skin->getFont();

    for (size_t i = 0; i < mEntries.size(); ++i)
    {
        int itemY = startY + static_cast<int>(i) * mItemHeight;
        if (itemY + mItemHeight < clip.y || itemY > rectBottom(clip))
            continue;

        bool sel = static_cast<int>(i) == mSelected;
        if (sel)
        {
            IntRect itemRect(clip.x, itemY, clip.width, mItemHeight);
            skin->draw2DRectangle(highlight, itemRect, &clip);
        }

        float iconSize = static_cast<float>(mItemHeight) - 4.f;
        if (mEntries[i].isDirectory)
            drawFolderIcon(batch, static_cast<float>(iconX), static_cast<float>(itemY) + 2.f, iconSize);
        else
            drawFileIcon(batch, static_cast<float>(iconX), static_cast<float>(itemY) + 2.f, iconSize);

        font->drawText(batch, mEntries[i].name, textX, itemY + 2, kDefaultFontSize, sel ? highlightText : normalText);
    }
}

void FileListView::drawDetails(Skin* skin, BatchRenderer* batch)
{
    IntRect clip = mAbsoluteClippingRect;
    clip.x += 1; clip.y += 1; clip.width -= 2; clip.height -= 2;
    if (mScrollBar && mScrollBar->isVisible())
        clip.width -= mScrollBar->getAbsoluteRect().width;

    const int sizeColW = 90;
    const int modColW = 150;
    int nameColW = Max(40, clip.width - sizeColW - modColW);

    int headerY = rectTop(mAbsoluteRect) + 1;
    IntRect headerRect(clip.x, headerY, clip.width, mHeaderHeight);
    skin->draw2DRectangle(skin->getColor(DefaultColor::Face), headerRect, &clip);

    Font* font = skin->getFont();
    Color headerText = skin->getColor(DefaultColor::ButtonText);
    int hx = clip.x + 4;

    auto drawHeaderLabel = [&](const char* label, int w, SortColumn col)
    {
        std::string text = label;
        if (mSortColumn == col)
            text += mSortAscending ? " ^" : " v";
        font->drawText(batch, text, hx, headerY + 2, kDefaultFontSize, headerText);
        hx += w;
    };
    drawHeaderLabel("Name", nameColW, SortColumn::Name);
    drawHeaderLabel("Size", sizeColW, SortColumn::Size);
    drawHeaderLabel("Modified", modColW, SortColumn::Modified);

    batch->SetColor(headerText.r, headerText.g, headerText.b, static_cast<unsigned char>(120));
    batch->DrawLine(static_cast<float>(clip.x), static_cast<float>(headerY + mHeaderHeight),
                    static_cast<float>(clip.x + clip.width), static_cast<float>(headerY + mHeaderHeight));

    int sbPos = mScrollBar ? mScrollBar->getPos() : 0;
    int startY = headerY + mHeaderHeight - sbPos;
    IntRect rowsClip = clip;
    rowsClip.y = headerY + mHeaderHeight;
    rowsClip.height = clip.height - mHeaderHeight;

    Color normalText = skin->getColor(DefaultColor::ButtonText);
    Color highlight = skin->getColor(DefaultColor::Highlight);
    Color highlightText = skin->getColor(DefaultColor::HighlightText);

    for (size_t i = 0; i < mEntries.size(); ++i)
    {
        int itemY = startY + static_cast<int>(i) * mItemHeight;
        if (itemY + mItemHeight < rowsClip.y || itemY > rectBottom(rowsClip))
            continue;

        bool sel = static_cast<int>(i) == mSelected;
        if (sel)
        {
            IntRect itemRect(clip.x, itemY, clip.width, mItemHeight);
            skin->draw2DRectangle(highlight, itemRect, &rowsClip);
        }

        Color tcol = sel ? highlightText : normalText;
        int nx = clip.x + 4;
        float iconSize = static_cast<float>(mItemHeight) - 4.f;
        if (mEntries[i].isDirectory)
            drawFolderIcon(batch, static_cast<float>(nx), static_cast<float>(itemY) + 2.f, iconSize);
        else
            drawFileIcon(batch, static_cast<float>(nx), static_cast<float>(itemY) + 2.f, iconSize);
        font->drawText(batch, mEntries[i].name, nx + mItemHeight, itemY + 2, kDefaultFontSize, tcol);

        if (!mEntries[i].isDirectory)
        {
            int sx = clip.x + nameColW + 4;
            font->drawText(batch, formatSize(mEntries[i].size), sx, itemY + 2, kDefaultFontSize, tcol);
        }

        int mx = clip.x + nameColW + sizeColW + 4;
        font->drawText(batch, formatTime(mEntries[i].modifiedTime), mx, itemY + 2, kDefaultFontSize, tcol);
    }
}

void FileListView::drawIcons(Skin* skin, BatchRenderer* batch)
{
    IntRect clip = mAbsoluteClippingRect;
    clip.x += 1; clip.y += 1; clip.width -= 2; clip.height -= 2;
    if (mScrollBar && mScrollBar->isVisible())
        clip.width -= mScrollBar->getAbsoluteRect().width;

    int sbPos = mScrollBar ? mScrollBar->getPos() : 0;
    int startY = rectTop(mAbsoluteRect) + 1 - sbPos;
    int startX = rectLeft(mAbsoluteRect) + 1;

    Color normalText = skin->getColor(DefaultColor::ButtonText);
    Color highlight = skin->getColor(DefaultColor::Highlight);
    Color highlightText = skin->getColor(DefaultColor::HighlightText);
    Font* font = skin->getFont();

    for (size_t i = 0; i < mEntries.size(); ++i)
    {
        int col = static_cast<int>(i) % mColumnsPerRow;
        int row = static_cast<int>(i) / mColumnsPerRow;
        int cellX = startX + col * mIconCellW;
        int cellY = startY + row * mIconCellH;

        if (cellY + mIconCellH < clip.y || cellY > rectBottom(clip))
            continue;

        bool sel = static_cast<int>(i) == mSelected;
        if (sel)
        {
            IntRect selRect(cellX + 2, cellY, mIconCellW - 4, mIconCellH - 2);
            skin->draw2DRectangle(highlight, selRect, &clip);
        }

        float iconSize = static_cast<float>(mIconCellW) * 0.5f;
        float iconX = static_cast<float>(cellX) + (mIconCellW - iconSize) * 0.5f;
        float iconY = static_cast<float>(cellY) + 6.f;
        if (mEntries[i].isDirectory)
            drawFolderIcon(batch, iconX, iconY, iconSize);
        else
            drawFileIcon(batch, iconX, iconY, iconSize);

        std::string line1, line2;
        wrapIconLabel(font, batch, mEntries[i].name, mIconCellW - 6, kDefaultFontSize, line1, line2);

        Color tcol = sel ? highlightText : normalText;
        int lineH = font->getLineHeight(16);
        int ty = cellY + static_cast<int>(iconSize) + 10;

        int w1 = font->getTextWidth(batch, line1, kDefaultFontSize);
        font->drawText(batch, line1, cellX + Max(0, (mIconCellW - w1) / 2), ty, kDefaultFontSize, tcol);

        if (!line2.empty())
        {
            int w2 = font->getTextWidth(batch, line2, kDefaultFontSize);
            font->drawText(batch, line2, cellX + Max(0, (mIconCellW - w2) / 2), ty + lineH, kDefaultFontSize, tcol);
        }
    }
}

void FileListView::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    if (mDrawBack)
        skin->drawSunkenPane(skin->getColor(DefaultColor::Window), false, true, mAbsoluteRect, &mAbsoluteClippingRect);

    switch (mViewMode)
    {
        case ViewMode::List: drawList(skin, batch); break;
        case ViewMode::Details: drawDetails(skin, batch); break;
        case ViewMode::Icons: drawIcons(skin, batch); break;
    }

    Element::draw();
}

bool FileListView::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::MouseWheel:
            if (mScrollBar)
            {
                int step = (mViewMode == ViewMode::Icons) ? mIconCellH / 2 : mItemHeight / 2;
                mScrollBar->setPos(mScrollBar->getPos() + (event.mouseWheel > 0 ? -1 : 1) * step);
            }
            return true;

        case EventType::MousePressed:
            if (isPointInside(event.mouseX, event.mouseY))
            {
                mEnvironment->setFocus(this);

                int col = getHeaderColumnAt(event.mouseX, event.mouseY);
                if (col >= 0)
                {
                    setSortColumn(static_cast<SortColumn>(col));
                    return true;
                }

                mSelecting = true;
            }
            return true;

        case EventType::MouseReleased:
            mSelecting = false;
            if (isPointInside(event.mouseX, event.mouseY))
                selectNew(getEntryAt(event.mouseX, event.mouseY), false);
            return true;

        case EventType::MouseMoved:
            if (mSelecting)
                selectNew(getEntryAt(event.mouseX, event.mouseY), true);
            return true;

        case EventType::KeyPressed:
        {
            int oldSelected = mSelected;
            int cols = (mViewMode == ViewMode::Icons) ? mColumnsPerRow : 1;

            if (event.keyCode == UI_KEY_DOWN && mSelected + cols < static_cast<int>(mEntries.size()))
                mSelected += cols;
            else if (event.keyCode == UI_KEY_UP && mSelected - cols >= 0)
                mSelected -= cols;
            else if (event.keyCode == UI_KEY_LEFT && mViewMode == ViewMode::Icons && mSelected > 0)
                --mSelected;
            else if (event.keyCode == UI_KEY_RIGHT && mViewMode == ViewMode::Icons &&
                     mSelected + 1 < static_cast<int>(mEntries.size()))
                ++mSelected;
            else if (event.keyCode == UI_KEY_HOME)
                mSelected = mEntries.empty() ? -1 : 0;
            else if (event.keyCode == UI_KEY_END)
                mSelected = mEntries.empty() ? -1 : static_cast<int>(mEntries.size()) - 1;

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

} // namespace UI
} // namespace Aurora
