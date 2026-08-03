#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

class Layout;

// A plain container widget - optionally draws a flat background, and
// optionally owns a Layout (HorizontalLayout/VerticalLayout, ...) that
// re-applies itself automatically whenever a child is added/removed or the
// panel itself is resized, instead of the caller having to remember to
// re-stack children by hand after every change.
class Panel : public Element
{
public:
    Panel(Environment* env, Element* parent, int id, const IntRect& rect);
    virtual ~Panel();

    virtual void draw() override;
    virtual void setRelativeRect(const IntRect& rect) override;
    virtual void addChild(Element* child) override;
    virtual void removeChild(Element* child) override;

    // Takes ownership - deletes any previously-set layout. Pass nullptr to
    // go back to manual layout (children keep whatever rect they're given).
    void setLayout(Layout* layout);
    Layout* getLayout() const { return mLayout; }

    void setDrawBackground(bool draw) { mDrawBackground = draw; }
    bool isDrawingBackground() const { return mDrawBackground; }

private:
    Layout* mLayout;
    bool mDrawBackground;
};

} // namespace UI
} // namespace Aurora
