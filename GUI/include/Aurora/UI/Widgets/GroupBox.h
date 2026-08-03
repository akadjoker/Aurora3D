#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

// Static bordered container with an optional title straddling the top
// border (classic Win32/Qt GroupBox look) - no drag, no title bar buttons,
// unlike Window. Also the exclusivity scope for RadioButton: radio buttons
// only compete with siblings under the same immediate parent, so putting a
// set of RadioButtons in one GroupBox groups them for free.
class GroupBox : public Element
{
public:
    GroupBox(Environment* env, Element* parent, int id, const IntRect& rect,
             const std::string& title = "");

    virtual void draw() override;

    // Y offset (relative to this GroupBox) below which child content should
    // be placed, so it doesn't sit under the title/border - same role as
    // Window::getTitleBarHeight().
    int getContentTop() const;
};

} // namespace UI
} // namespace Aurora
