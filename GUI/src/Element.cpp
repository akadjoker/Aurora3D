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
    , mVisible(true)
    , mEnabled(true)
    , mSubElement(false)
    , mNotClipped(false)
{
    if (mParent)
        mParent->addChild(this);
}

Element::~Element()
{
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

void Element::setRelativeRect(const IntRect& rect)
{
    mRelativeRect = rect;
    updateAbsolutePosition();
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
    else
    {
        // Root element: clip to screen (will be set by Environment).
        parentClip = mAbsoluteClippingRect;
        hasParentClip = true;
    }

    setRect(mAbsoluteRect,
            parentAbsX + mRelativeRect.x,
            parentAbsY + mRelativeRect.y,
            mRelativeRect.width,
            mRelativeRect.height);

    if (mNotClipped)
    {
        mAbsoluteClippingRect = mAbsoluteRect;
    }
    else if (hasParentClip)
    {
        clipRects(mAbsoluteRect, parentClip, mAbsoluteClippingRect);
    }
    else
    {
        mAbsoluteClippingRect = mAbsoluteRect;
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
