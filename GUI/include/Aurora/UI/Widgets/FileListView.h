#pragma once

#include "Aurora/UI/Element.h"
#include "Aurora/Types.h"
#include <string>
#include <vector>

namespace Aurora
{
namespace UI
{

class ScrollBar;

 
class FileListView : public Element
{
public:
    enum class ViewMode { List, Details, Icons };
    enum class SortColumn { Name, Size, Modified };

    struct FileEntry
    {
        std::string name;
        std::string fullPath;
        bool isDirectory;
        uint64 size;
        int64 modifiedTime;
    };

    FileListView(Environment* env, Element* parent, int id, const IntRect& rect, bool drawBack = true);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    void setEntries(std::vector<FileEntry> entries);
    void clear();

    void setViewMode(ViewMode mode);
    ViewMode getViewMode() const { return mViewMode; }

    void setSortColumn(SortColumn column);
    SortColumn getSortColumn() const { return mSortColumn; }
    bool isSortAscending() const { return mSortAscending; }

    int getSelected() const { return mSelected; }
    void setSelected(int index);
    const FileEntry* getEntry(int index) const;
    const FileEntry* getSelectedEntry() const { return getEntry(mSelected); }

    // Call after changing the widget's rect directly (e.g. a resizing parent
    // dialog) — column count, scrollbar geometry, and content extent all
    // depend on the current size and aren't recomputed automatically.
    void refreshLayout() { recalcLayout(); }

private:
    void sortEntries();
    void recalcLayout();
    void recalculateScrollPos();
    int getEntryAt(int x, int y) const;
    int getHeaderColumnAt(int x, int y) const;
    void selectNew(int index, bool onlyHover);
    void notifyChanged(bool selectedAgain);

    void drawList(class Skin* skin, class BatchRenderer* batch);
    void drawDetails(class Skin* skin, class BatchRenderer* batch);
    void drawIcons(class Skin* skin, class BatchRenderer* batch);
    void drawFolderIcon(class BatchRenderer* batch, float x, float y, float size);
    void drawFileIcon(class BatchRenderer* batch, float x, float y, float size);
    std::string formatSize(uint64 bytes) const;
    std::string formatTime(int64 unixTime) const;

    std::vector<FileEntry> mEntries;
    ViewMode mViewMode;
    SortColumn mSortColumn;
    bool mSortAscending;

    int mSelected;
    bool mSelecting;
    bool mDrawBack;

    int mItemHeight;
    int mHeaderHeight;
    int mIconCellW;
    int mIconCellH;
    int mColumnsPerRow;

    ScrollBar* mScrollBar;

    double mLastClickTime;
    int mLastClickIndex;
};

} // namespace UI
} // namespace Aurora
