#pragma once

#include "Aurora/UI/Element.h"
#include <string>
#include <vector>

namespace Aurora
{
namespace UI
{

class ScrollBar;

// Generic hierarchical list - like ListBox, but items can have children
// and be collapsed/expanded (Unity/Godot-style scene hierarchy). Item
// identity is an opaque int handle (stable across inserts/removes
// elsewhere in the tree, same convention as ListBox's index-based API),
// with an optional per-item icon (a plain GL texture id, like Image/
// Button::setIconDraw use - not a fixed Skin icon, since node-type icons
// are supplied by the app) and an opaque userData pointer so callers can
// map an item back to their own domain object (e.g. a GameObject*)
// without this widget knowing anything about Scene/GameObject.
//
// Press-drag a row and drop it on another to reparent it (Unity/Godot-
// style): dropping on the top third of a row inserts before it, the
// bottom third inserts after it (same level as the target), and the
// middle third makes it the target's last child. Dropping onto itself or
// one of its own descendants is rejected (would create a cycle).
class TreeView : public Element
{
public:
    TreeView(Environment* env, Element* parent, int id, const IntRect& rect,
             bool drawBack = true);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    // Re-fits the scrollbar (rect + max/visibility) to the new size -
    // without this, shrinking the box (e.g. its owning Window resized
    // smaller) left the scrollbar's old rect/visibility in place, hiding
    // rows with no way to reach them.
    virtual void setRelativeRect(const IntRect& rect) override;

    // Returns the new item's handle, or -1 if parentItem is not a valid
    // handle. parentItem = -1 means a root-level item.
    int addItem(const std::string& text, int parentItem = -1,
                unsigned int iconTextureId = 0, void* userData = nullptr);
    void removeItem(int item); // also removes its descendants
    void clear();

    int getItemCount() const { return static_cast<int>(mItems.size()); }
    bool isValidItem(int item) const;

    const std::string& getItemText(int item) const;
    void setItemText(int item, const std::string& text);

    unsigned int getItemIcon(int item) const;
    void setItemIcon(int item, unsigned int textureId);

    void* getItemUserData(int item) const;
    void setItemUserData(int item, void* userData);

    int getItemParent(int item) const;
    const std::vector<int>& getItemChildren(int item) const;

    bool isExpanded(int item) const;
    void setExpanded(int item, bool expanded);
    void toggleExpanded(int item);

    int getSelected() const { return mSelected; }
    void setSelected(int item);

    // Moves 'item' to be a child of 'newParent' (-1 = root level). If
    // 'insertRelativeTo' is a valid sibling handle in the destination list,
    // 'item' is inserted right before/after it; otherwise it's appended.
    // Does nothing if that would make an item its own ancestor.
    void reparentItem(int item, int newParent, int insertRelativeTo = -1, bool insertBefore = true);

    // Handle of the item moved by the most recently completed drag, or -1 -
    // for an app to query after receiving EventType::TreeItemMoved, same
    // role as ContextMenu::getSelectedItem() for MenuItemSelected.
    int getLastMovedItem() const { return mLastMovedItem; }

private:
    struct TreeItem
    {
        std::string text;
        unsigned int iconTextureId = 0;
        void* userData = nullptr;
        int parent = -1;
        std::vector<int> children;
        bool expanded = true;
        bool alive = true; // soft-deleted slots stay in mItems so handles stay stable
    };

    // One entry per currently-visible row (ancestors all expanded), in
    // draw/hit-test order - rebuilt whenever structure or expand state
    // changes. depth is the indent level (root items are depth 0).
    struct VisibleRow
    {
        int item;
        int depth;
    };

    enum class DropPosition
    {
        Before,
        After,
        Inside,
    };

    void rebuildVisibleRows();
    void appendVisibleRows(int item, int depth);
    void recalculateScroll();
    int getRowAt(int x, int y) const;
    IntRect getExpanderRect(const IntRect& rowRect, int depth) const;
    IntRect getRowRect(int visibleRowIndex) const;
    bool isDescendantOrSelf(int item, int possibleAncestor) const;
    void updateDragTarget(int x, int y);
    void performDrop();

    std::vector<TreeItem> mItems;
    std::vector<int> mRootItems;
    std::vector<VisibleRow> mVisibleRows;
    bool mVisibleRowsDirty;

    int mSelected;
    int mRowHeight;
    int mIndentWidth;
    bool mDrawBack;
    bool mSelecting;
    ScrollBar* mScrollBar;

    // Drag-to-reparent state.
    int mDragItem;
    int mDragStartX;
    int mDragStartY;
    bool mDragging;
    int mDropTargetRow; // index into mVisibleRows, or -1
    DropPosition mDropPosition;
    int mLastMovedItem;
};

} // namespace UI
} // namespace Aurora
