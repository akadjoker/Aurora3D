#include "Aurora/UI/Element.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/Batch.h"
#include <algorithm>

namespace Aurora
{
namespace UI
{

Element::Element(Environment* env, Element* parent, int id, const IntRect& rect)
    : mEnvironment(env)
    , mParent(parent)
    , mRelativeRect(rect)
    , mAbsoluteRect(rect)
    , mAbsoluteClippingRect(rect)
    , mId(id)
    , mType(ElementType::Generic)
    , mVisible(true)
    , mEnabled(true)
    , mSubElement(false)
    , mNotClipped(false)
    , mAnchorLeft(false)
    , mAnchorTop(false)
    , mAnchorRight(false)
    , mAnchorBottom(false)
    , mAnchorMarginLeft(0)
    , mAnchorMarginTop(0)
    , mAnchorMarginRight(0)
    , mAnchorMarginBottom(0)
{
    if (mParent)
        mParent->addChild(this);
}

Element::~Element()
{
    // Environment keeps a few non-owning pointers into the tree (focus,
    // hover and the element whose release is being suppressed). Clear them
    // before this object's storage becomes invalid. Children notify the
    // environment in turn while removeAllChildren() destroys the subtree.
    if (mEnvironment)
        mEnvironment->onElementDestroyed(this);

    removeAllChildren();
    if (mParent)
        mParent->removeChild(this);
}

void Element::addChild(Element* child)
{
    if (!child)
        return;

    if (child->mParent != this)
    {
        if (child->mParent)
            child->mParent->removeChild(child);
        child->mParent = this;
    }

    if (std::find(mChildren.begin(), mChildren.end(), child) == mChildren.end())
        mChildren.push_back(child);

    child->updateAbsolutePosition();
}

void Element::removeChild(Element* child)
{
    if (!child)
        return;

    auto it = std::find(mChildren.begin(), mChildren.end(), child);
    if (it != mChildren.end())
    {
        mChildren.erase(it);
        child->mParent = nullptr;
    }
}

void Element::removeAllChildren()
{
    while (!mChildren.empty())
    {
        Element* child = mChildren.back();
        mChildren.pop_back();
        child->mParent = nullptr;
        delete child;
    }
}

void Element::update(float dt)
{
    // update() can emit GUI events (Timer is the obvious example), and an
    // application callback may add/remove children in response. Iterate a
    // snapshot so mutating mChildren cannot invalidate this traversal, and
    // skip entries that were removed before their turn.
    const std::vector<Element*> children = mChildren;
    for (Element* child : children)
    {
        if (std::find(mChildren.begin(), mChildren.end(), child) != mChildren.end())
            child->update(dt);
    }
}

void Element::setRelativeRect(const IntRect& rect)
{
    mRelativeRect = rect;
    updateAbsolutePosition();

    for (Element* child : mChildren)
        child->reflowAnchors(mRelativeRect.width, mRelativeRect.height);
}

void Element::setAnchors(bool left, bool top, bool right, bool bottom)
{
    mAnchorLeft = left;
    mAnchorTop = top;
    mAnchorRight = right;
    mAnchorBottom = bottom;

    int parentWidth = mParent ? mParent->getRelativeRect().width : mRelativeRect.width;
    int parentHeight = mParent ? mParent->getRelativeRect().height : mRelativeRect.height;

    mAnchorMarginLeft = mRelativeRect.x;
    mAnchorMarginTop = mRelativeRect.y;
    mAnchorMarginRight = parentWidth - rectRight(mRelativeRect);
    mAnchorMarginBottom = parentHeight - rectBottom(mRelativeRect);
}

void Element::reflowAnchors(int parentWidth, int parentHeight)
{
    if (!hasAnchors())
        return;

    IntRect r = mRelativeRect;

    if (mAnchorLeft && mAnchorRight)
    {
        r.x = mAnchorMarginLeft;
        r.width = Max(0, parentWidth - mAnchorMarginLeft - mAnchorMarginRight);
    }
    else if (mAnchorRight)
        r.x = parentWidth - mAnchorMarginRight - r.width;
    else if (mAnchorLeft)
        r.x = mAnchorMarginLeft;

    if (mAnchorTop && mAnchorBottom)
    {
        r.y = mAnchorMarginTop;
        r.height = Max(0, parentHeight - mAnchorMarginTop - mAnchorMarginBottom);
    }
    else if (mAnchorBottom)
        r.y = parentHeight - mAnchorMarginBottom - r.height;
    else if (mAnchorTop)
        r.y = mAnchorMarginTop;

    setRelativeRect(r); // cascades into any of this element's own anchored children
}

void Element::updateAbsolutePosition()
{
    int parentAbsX = 0;
    int parentAbsY = 0;
    IntRect parentClip;
    bool hasParentClip = false;

    if (mParent)
    {
        parentAbsX = rectLeft(mParent->mAbsoluteRect);
        parentAbsY = rectTop(mParent->mAbsoluteRect);
        parentClip = mParent->mAbsoluteClippingRect;
        hasParentClip = true;
    }
    // Root element (mParent == nullptr): nothing to clip against, so
    // hasParentClip stays false and the branch below just sets the clip to
    // its own rect - see that branch for why this matters.

    setRect(mAbsoluteRect,
            parentAbsX + mRelativeRect.x,
            parentAbsY + mRelativeRect.y,
            mRelativeRect.width,
            mRelativeRect.height);

    if (mNotClipped || !hasParentClip)
    {
        // For the root specifically: this used to intersect mAbsoluteRect
        // against parentClip = mAbsoluteClippingRect - i.e. its own PRE-
        // UPDATE clipping rect - so the clip could only ever shrink or
        // stay the same across resizes, never grow back, since it was
        // always intersected against whatever it happened to be at
        // construction time. Root has no real parent to clip against, so
        // its clip is just its own (freshly computed) rect, full stop.
        mAbsoluteClippingRect = mAbsoluteRect;
    }
    else
    {
        clipRects(mAbsoluteRect, parentClip, mAbsoluteClippingRect);
    }

    for (Element* child : mChildren)
        child->updateAbsolutePosition();
}

void Element::bringToFront(Element* child)
{
    auto it = std::find(mChildren.begin(), mChildren.end(), child);
    if (it != mChildren.end())
    {
        mChildren.erase(it);
        mChildren.push_back(child);
    }
}

void Element::sendToBack(Element* child)
{
    auto it = std::find(mChildren.begin(), mChildren.end(), child);
    if (it != mChildren.end())
    {
        mChildren.erase(it);
        mChildren.insert(mChildren.begin(), child);
    }
}

void Element::applyClip(BatchRenderer* batch) const
{
    if (!batch)
        return;
    batch->SetClipRect(static_cast<float>(mAbsoluteClippingRect.x),
                       static_cast<float>(mAbsoluteClippingRect.y),
                       static_cast<float>(mAbsoluteClippingRect.width),
                       static_cast<float>(mAbsoluteClippingRect.height));
}

bool Element::isPointInside(int x, int y) const
{
    return UI::isPointInside(mAbsoluteRect, x, y);
}

bool Element::onEvent(const Event& event)
{
    (void)event;
    if (mParent)
        return mParent->onEvent(event);
    if (mEnvironment)
        return mEnvironment->onGuiEvent(event);
    return false;
}

void Element::draw()
{
    if (!mVisible)
        return;

    for (Element* child : mChildren)
    {
        if (child->isVisible())
            child->draw();
    }
}

} // namespace UI
} // namespace Aurora
