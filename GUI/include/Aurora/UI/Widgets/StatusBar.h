#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

// A bar docked to the bottom edge of its parent, full width, fixed height -
// VSCode-style status bar. Stretches its width via the anchor system
// (left+right+bottom anchored, top left alone - same "hug an edge, stretch
// the perpendicular axis" trick SidePanel uses for height, just rotated).
//
// Add your own widgets as children of getContentArea() and call
// stackContentHorizontally() to lay them out left-to-right in a single row.
class StatusBar : public Element
{
public:
    StatusBar(Environment* env, Element* parent, int id, int height);

    virtual void draw() override;

    Element* getContentArea() const { return mContent; }

    // Repositions the content area's existing children into a single row,
    // full content-height, left to right in their current order, 'gap'
    // pixels apart with 'padding' pixels of margin all around. Call again
    // after adding/removing a child.
    void stackContentHorizontally(int padding = 6, int gap = 8);

private:
    Element* mContent;
};

} // namespace UI
} // namespace Aurora
