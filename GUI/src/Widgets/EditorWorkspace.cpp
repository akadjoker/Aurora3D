#include "Aurora/UI/Widgets/EditorWorkspace.h"
#include "Aurora/UI/Widgets/BottomPanel.h"
#include "Aurora/UI/Widgets/Panel.h"
#include "Aurora/UI/Environment.h"

namespace Aurora
{
namespace UI
{

EditorWorkspace::EditorWorkspace(Environment* env, Element* parent, int id, const IntRect& rect)
    : Element(env, parent, id, rect)
    , mLeft(nullptr)
    , mRight(nullptr)
    , mBottom(nullptr)
    , mCenter(nullptr)
    , mRelayouting(false)
{
    setType(ElementType::EditorWorkspace);

    // Created first so side/bottom chrome is later in child order and
    // therefore renders above centre content at shared edges.
    mCenter = new Panel(mEnvironment, this, -1,
                        IntRect(0, 0, rect.width, rect.height));
    mCenter->setAnchors(true, true, true, true);
}

SidePanel* EditorWorkspace::addSidePanel(DockSide side, int expandedWidth,
                                         int id, const std::string& title,
                                         SidePanelMode mode)
{
    SidePanel*& slot = (side == DockSide::Left) ? mLeft : mRight;
    if (slot)
        return slot;

    slot = new SidePanel(mEnvironment, this, id, side, Max(20, expandedWidth), title, mode);
    relayout();
    return slot;
}

BottomPanel* EditorWorkspace::addBottomPanel(int expandedHeight, int id,
                                             const std::string& title)
{
    if (mBottom)
        return mBottom;

    mBottom = new BottomPanel(mEnvironment, this, id, Max(20, expandedHeight), title);
    relayout();
    return mBottom;
}

void EditorWorkspace::setRelativeRect(const IntRect& rect)
{
    Element::setRelativeRect(rect);
    relayout();
}

void EditorWorkspace::removeChild(Element* child)
{
    if (child == mLeft) mLeft = nullptr;
    if (child == mRight) mRight = nullptr;
    if (child == mBottom) mBottom = nullptr;
    if (child == mCenter) mCenter = nullptr;
    Element::removeChild(child);
    relayout();
}

void EditorWorkspace::refreshWorkspaceRect()
{
    if (!mParent)
        return;

    if (mParent == mEnvironment->getRoot())
        setRelativeRect(mEnvironment->getWorkspaceRect());
    else
        setRelativeRect(IntRect(0, 0, mParent->getRelativeRect().width,
                                mParent->getRelativeRect().height));
}

void EditorWorkspace::relayout()
{
    if (mRelayouting || !mCenter)
        return;
    mRelayouting = true;

    const int width = Max(0, mRelativeRect.width);
    const int height = Max(0, mRelativeRect.height);
    const int leftWidth = (mLeft && mLeft->isVisible()) ? Min(width, mLeft->getCurrentWidth()) : 0;
    const int rightWidth = (mRight && mRight->isVisible())
        ? Min(Max(0, width - leftWidth), mRight->getCurrentWidth()) : 0;
    const int innerWidth = Max(0, width - leftWidth - rightWidth);
    const int bottomHeight = (mBottom && mBottom->isVisible())
        ? Min(height, mBottom->getCurrentHeight()) : 0;
    const int centerHeight = Max(0, height - bottomHeight);

    if (mLeft)
        mLeft->setRelativeRect(IntRect(0, 0, leftWidth, height));
    if (mRight)
        mRight->setRelativeRect(IntRect(width - rightWidth, 0, rightWidth, height));
    if (mBottom)
        mBottom->setRelativeRect(IntRect(leftWidth, centerHeight, innerWidth, bottomHeight));
    mCenter->setRelativeRect(IntRect(leftWidth, 0, innerWidth, centerHeight));

    mRelayouting = false;
}

} // namespace UI
} // namespace Aurora
