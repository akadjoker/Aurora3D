#pragma once

#include "Aurora/UI/Element.h"
#include <string>
#include <vector>

namespace Aurora
{
namespace UI
{

class ScrollBar;

class ListBox : public Element
{
public:
    ListBox(Environment* env, Element* parent, int id, const IntRect& rect,
            bool clip = true, bool drawBack = false);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    // Re-fits the scrollbar (rect + max/visibility) to the new size -
    // without this, shrinking the box (e.g. its owning Window resized
    // smaller) left the scrollbar's old rect/visibility in place, hiding
    // items with no way to reach them.
    virtual void setRelativeRect(const IntRect& rect) override;

    int addItem(const std::string& text);
    void removeItem(int index);
    void clear();

    int getItemCount() const { return static_cast<int>(mItems.size()); }
    const std::string& getItemText(int index) const;

    int getSelected() const { return mSelected; }
    void setSelected(int index);

    void setItemHeight(int height) { mItemHeightOverride = height; recalculateItemHeight(); }
    int getItemHeight() const { return mItemHeight; }

private:
    struct ListItem
    {
        std::string text;
    };

    void recalculateItemHeight();
    void recalculateScrollPos();
    int getItemAt(int x, int y) const;
    void selectNew(int index, bool onlyHover);
    void notifyChanged(bool selectedAgain);

    std::vector<ListItem> mItems;
    int mSelected;
    int mItemHeight;
    int mItemHeightOverride;
    int mTotalItemHeight;
    bool mSelecting;
    bool mClip;
    bool mDrawBack;
    ScrollBar* mScrollBar;

    // Double-click-style "select again" detection (same item, within a short
    // window) — mirrors Irrlicht's CGUIListBox::selectNew, which is what
    // lets a second click on the same row (e.g. entering a folder) fire
    // ListBoxSelectedAgain instead of doing nothing.
    double mLastClickTime;
    int mLastClickIndex;
};

} // namespace UI
} // namespace Aurora
