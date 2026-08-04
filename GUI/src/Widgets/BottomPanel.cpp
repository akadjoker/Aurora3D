#include "Aurora/UI/Widgets/BottomPanel.h"
#include "Aurora/UI/Widgets/EditorWorkspace.h"
#include "Aurora/UI/Widgets/SidePanel.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

BottomPanel::BottomPanel(Environment* env, Element* parent, int id, int expandedHeight, const std::string& title)
    : Element(env, parent, id, IntRect(0, 0, 0, expandedHeight))
    , mExpandedHeight(expandedHeight)
    , mExpanded(true)
    , mHandleHovered(false)
    , mContent(nullptr)
{
    setType(ElementType::BottomPanel);
    setText(title);

    refreshInsets(); // sets rect + anchors; mContent still null, so it skips repositioning that

    // A plain Element, not one of the drawable widgets - just a container
    // to hold the caller's own widgets, with nothing of its own to draw.
    mContent = new Element(mEnvironment, this, -1,
                          IntRect(0, kHandleHeight, mRelativeRect.width, contentHeight()));
}

int BottomPanel::contentHeight() const
{
    return Max(0, mRelativeRect.height - kHandleHeight);
}

IntRect BottomPanel::getHandleRect() const
{
    return IntRect(0, 0, mRelativeRect.width, kHandleHeight);
}

void BottomPanel::refreshInsets()
{
    int parentWidth = mParent ? mParent->getRelativeRect().width : mRelativeRect.width;
    int parentHeight = mParent ? mParent->getRelativeRect().height : mExpandedHeight;

    // Narrow to fit between any visible Left/Right-docked SidePanel
    // (reclaiming that space automatically when one collapses), and stop
    // above any visible StatusBar - instead of the caller having to know
    // either of those and account for them by hand.
    int leftInset = 0;
    int rightInset = 0;
    int bottomInset = 0;
    if (mParent)
    {
        for (Element* sibling : mParent->getChildren())
        {
            if (!sibling->isVisible() || sibling == this)
                continue;
            if (sibling->getType() == ElementType::SidePanel)
            {
                SidePanel* side = static_cast<SidePanel*>(sibling);
                if (side->getDockSide() == DockSide::Left)
                    leftInset = Max(leftInset, rectRight(side->getRelativeRect()));
                else
                    rightInset = Max(rightInset, parentWidth - side->getRelativeRect().x);
            }
            else if (sibling->getType() == ElementType::StatusBar)
                bottomInset = Max(bottomInset, parentHeight - sibling->getRelativeRect().y);
        }
    }

    int height = mExpanded ? mExpandedHeight : kHandleHeight;
    int x = leftInset;
    int y = parentHeight - bottomInset - height;
    int width = Max(0, parentWidth - leftInset - rightInset);

    setRelativeRect(IntRect(x, y, width, height));

    // Re-capture anchor margins at this rect - otherwise the next parent
    // resize would reflow against stale margins from before this call.
    // Left+right+bottom anchored (not top): stretches width, stays pinned
    // to the bottom, keeps its own height - same trick StatusBar uses.
    setAnchors(true, false, true, true);

}

void BottomPanel::setRelativeRect(const IntRect& rect)
{
    Element::setRelativeRect(rect);
    if (mContent)
        mContent->setRelativeRect(IntRect(0, kHandleHeight, rect.width, contentHeight()));
}

void BottomPanel::setVisible(bool visible)
{
    if (mVisible == visible)
        return;
    Element::setVisible(visible);
    if (mParent && mParent->getType() == ElementType::EditorWorkspace)
        static_cast<EditorWorkspace*>(mParent)->relayout();
    else
        refreshInsets();
}

void BottomPanel::setExpanded(bool expanded)
{
    if (mExpanded == expanded)
        return;
    mExpanded = expanded;

    if (mContent)
        mContent->setVisible(mExpanded);

    if (mParent && mParent->getType() == ElementType::EditorWorkspace)
        static_cast<EditorWorkspace*>(mParent)->relayout();
    else
        refreshInsets();
}

void BottomPanel::toggleExpanded()
{
    setExpanded(!mExpanded);
}

void BottomPanel::stackContentHorizontally(int padding, int gap)
{
    stackHorizontally(mContent, padding, gap);
}

bool BottomPanel::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::ElementHovered:
            if (event.caller == this)
                mHandleHovered = true;
            return true;

        case EventType::ElementLeft:
            if (event.caller == this)
                mHandleHovered = false;
            return true;

        case EventType::MouseReleased:
            if (UI::isPointInside(getHandleRect(),
                                  event.mouseX - rectLeft(mAbsoluteRect),
                                  event.mouseY - rectTop(mAbsoluteRect)))
            {
                toggleExpanded();
            }
            return true;

        default:
            break;
    }

    return Element::onEvent(event);
}

void BottomPanel::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    skin->drawSunkenPane(skin->getColor(DefaultColor::Face), false, true, mAbsoluteRect, &mAbsoluteClippingRect);

    IntRect handleAbs = getHandleRect();
    handleAbs.x += rectLeft(mAbsoluteRect);
    handleAbs.y += rectTop(mAbsoluteRect);

    Color handleColor = mHandleHovered ? skin->getColor(DefaultColor::ActiveBorder)
                                       : skin->getColor(DefaultColor::Shadow);
    skin->draw2DRectangle(handleColor, handleAbs, &mAbsoluteClippingRect);

    if (mExpanded && !mText.empty())
    {
        Font* font = skin->getFont();
        const int fontSize = kDefaultFontSize;
        int textX = handleAbs.x + 8;
        int textY = handleAbs.y + (kHandleHeight - (font ? font->getLineHeight(fontSize) : 16)) / 2;
        font->drawText(batch, mText, textX, textY, fontSize, skin->getColor(DefaultColor::ButtonText));
    }

    // Arrow: points down when expanded (click to collapse that way),
    // up when collapsed (click to reveal it) - same idea as SidePanel's.
    float cx = static_cast<float>(handleAbs.x + handleAbs.width - kHandleHeight / 2);
    float cy = static_cast<float>(handleAbs.y + handleAbs.height / 2);
    const float s = 5.0f;
    batch->SetColor(static_cast<unsigned char>(255), 255, 255, 255);
    if (mExpanded)
        batch->DrawTriangle(cx - s, cy - s * 0.6f, cx + s, cy - s * 0.6f, cx, cy + s * 0.6f);
    else
        batch->DrawTriangle(cx - s, cy + s * 0.6f, cx + s, cy + s * 0.6f, cx, cy - s * 0.6f);

    Element::draw();
}

} // namespace UI
} // namespace Aurora
