#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

// A panel docked to the bottom edge of its parent, that collapses to a
// thin horizontal handle strip on click - the same idea as SidePanel,
// rotated 90 degrees. Aware of its neighbors so it doesn't have to be told
// where to sit: starts above any visible StatusBar, and narrows itself to
// fit between any visible Left/Right-docked SidePanel (expanding to
// reclaim that space automatically when one of them collapses) - see
// refreshInsets(). This kind of mutual-awareness between a fixed set of
// dock slots (top/bottom/left/right + a status bar) covers the common
// editor-layout case without needing a full drag-and-drop docking system.
//
// Add your own widgets as children of getContentArea() to put something
// inside it; stackContentHorizontally() is a light "one widget per column,
// full height, left to right" layout helper for the common case.
class BottomPanel : public Element
{
public:
    BottomPanel(Environment* env, Element* parent, int id, int expandedHeight, const std::string& title = "");

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;
    virtual void setRelativeRect(const IntRect& rect) override;
    virtual void setVisible(bool visible) override;

    void setExpanded(bool expanded);
    bool isExpanded() const { return mExpanded; }
    int getExpandedHeight() const { return mExpandedHeight; }
    int getCurrentHeight() const { return mExpanded ? mExpandedHeight : kHandleHeight; }
    void toggleExpanded();

    // Where to add your own widgets - sized to the panel's content area
    // (excludes the collapse handle strip).
    Element* getContentArea() const { return mContent; }

    void stackContentHorizontally(int padding = 8, int gap = 6);

    // Recomputes the panel's horizontal extent (from visible Left/Right
    // SidePanel siblings) and vertical position (above any visible
    // StatusBar sibling), and re-applies it - only expandedHeight is really
    // the caller's to decide. Called automatically on construction, on
    // expand/collapse, and by Environment whenever a SidePanel/StatusBar
    // changes elsewhere.
    void refreshInsets();

private:
    static const int kHandleHeight = 20;
    static const int kTitleRowHeight = 24;

    IntRect getHandleRect() const;
    int contentHeight() const;

    int mExpandedHeight;
    bool mExpanded;
    bool mHandleHovered;
    Element* mContent;
};

} // namespace UI
} // namespace Aurora
