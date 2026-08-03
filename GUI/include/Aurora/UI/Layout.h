#pragma once

namespace Aurora
{
namespace UI
{

class Element;

// A pluggable child-arrangement strategy for Panel - set one via
// Panel::setLayout() and it re-applies itself automatically whenever a
// child is added/removed or the panel itself is resized (see
// Panel::addChild()/removeChild()/setRelativeRect()), instead of the
// caller having to remember to re-stack children by hand after every
// change.
class Layout
{
public:
    virtual ~Layout() {}
    virtual void apply(Element* container) = 0;
};

// Single row, in child order, 'gap' apart with 'padding' all around -
// stretches each child's height to fill the container, keeps each child's
// own width. Thin wrapper around stackHorizontally() (Types.h) - Layout/
// Panel is the self-organizing object model around that same math.
class HorizontalLayout : public Layout
{
public:
    HorizontalLayout(int padding = 8, int gap = 6) : mPadding(padding), mGap(gap) {}
    virtual void apply(Element* container) override;

private:
    int mPadding;
    int mGap;
};

// Single column, in child order, 'gap' apart with 'padding' all around -
// stretches each child's width to fill the container, keeps each child's
// own height. Thin wrapper around stackVertically() (Types.h).
class VerticalLayout : public Layout
{
public:
    VerticalLayout(int padding = 8, int gap = 6) : mPadding(padding), mGap(gap) {}
    virtual void apply(Element* container) override;

private:
    int mPadding;
    int mGap;
};

} // namespace UI
} // namespace Aurora
