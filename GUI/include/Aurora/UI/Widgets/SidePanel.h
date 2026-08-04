#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

enum class DockSide
{
    Left,
    Right,
};

enum class SidePanelMode
{
    Collapsible, // click the 20px handle to close/open
    Resizable,   // drag the 5px inner edge; dragging a collapsed panel opens it
};

// A panel docked to the left or right edge of its parent, that collapses
// to a thin handle strip on click (a small arrow tab, like the Unity/
// Godot inspector's collapse arrow) instead of taking up space when not
// needed. Stretches to fill its parent's height via the anchor system
// (top+bottom anchored) - resizing the parent just works, no extra code
// needed here for that.
//
// Add your own widgets as children of getContentArea() to put something
// inside it; stackContentVertically() is a light "one widget per row,
// full width, top to bottom" layout helper for the common case - not a
// full flex/grid system.
class SidePanel : public Element
{
public:
    // The caller only owns 'side'/'expandedWidth' - x/y/width/height are
    // all computed by the panel itself (see refreshInsets()) from the
    // parent's size and whatever Menu/Toolbar/StatusBar chrome exists
    // alongside it, so there's no rect to get wrong/stale.
    SidePanel(Environment* env, Element* parent, int id,
              DockSide side, int expandedWidth, const std::string& title = "",
              SidePanelMode mode = SidePanelMode::Collapsible);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;
    virtual void setRelativeRect(const IntRect& rect) override;
    virtual void setVisible(bool visible) override;

    void setExpanded(bool expanded);
    bool isExpanded() const { return mExpanded; }
    void toggleExpanded();

    DockSide getDockSide() const { return mSide; }
    SidePanelMode getMode() const { return mMode; }
    void setMode(SidePanelMode mode);
    int getExpandedWidth() const { return mExpandedWidth; }
    void setExpandedWidth(int width);
    int getCurrentWidth() const { return mExpanded ? mExpandedWidth : handleWidth(); }

    // Recomputes the panel's vertical extent from its visible Menu/Toolbar
    // (top) and StatusBar (bottom) siblings under the same parent, and
    // re-applies it - only the panel's width (expandedWidth) and dock side
    // are really the caller's to decide; height/y always come from
    // whatever chrome happens to exist. Called automatically on
    // construction, on expand/collapse, and by Environment whenever a
    // Menu/Toolbar/StatusBar is added elsewhere - call it yourself too if
    // you show/hide one of those after the fact.
    void refreshInsets();

    // Where to add your own widgets - sized to the panel's content area
    // (excludes the collapse handle strip and title row).
    Element* getContentArea() const { return mContent; }

    // Repositions the content area's existing children into a single
    // column, full content-width, stacked top to bottom in their current
    // order, 'gap' pixels apart with 'padding' pixels of margin all
    // around. Call again after adding/removing a child.
    void stackContentVertically(int padding = 8, int gap = 6);

private:
    static const int kHandleWidth = 20;
    static const int kSplitterWidth = 5;
    static const int kTitleRowHeight = 24;
    static const int kMinExpandedWidth = 40;

    IntRect getHandleRect() const;
    int handleWidth() const { return mMode == SidePanelMode::Resizable ? kSplitterWidth : kHandleWidth; }
    int contentWidth() const;
    void requestRelayout();

    DockSide mSide;
    SidePanelMode mMode;
    int mExpandedWidth;
    bool mExpanded;
    bool mHandleHovered;
    bool mResizing;
    Element* mContent;
};

} // namespace UI
} // namespace Aurora
