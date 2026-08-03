#include "Aurora/UI/Widgets/SidePanel.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

SidePanel::SidePanel(Environment* env, Element* parent, int id,
                     DockSide side, int expandedWidth, const std::string& title)
    : Element(env, parent, id, IntRect(0, 0, expandedWidth, 0))
    , mSide(side)
    , mExpandedWidth(expandedWidth)
    , mExpanded(true)
    , mHandleHovered(false)
    , mContent(nullptr)
{
    setType(ElementType::SidePanel);
    setText(title);

    refreshInsets(); // sets rect + anchors; mContent still null, so it skips repositioning that

    int contentX = (mSide == DockSide::Left) ? 0 : kHandleWidth;
    int contentY = title.empty() ? 0 : kTitleRowHeight;
    // A plain Element, not one of the drawable widgets - just a container
    // to hold the caller's own widgets, with nothing of its own to draw.
    mContent = new Element(mEnvironment, this, -1,
                          IntRect(contentX, contentY, contentWidth(), mRelativeRect.height - contentY));
}

void SidePanel::refreshInsets()
{
    int parentWidth = mParent ? mParent->getRelativeRect().width : mExpandedWidth;
    int parentHeight = mParent ? mParent->getRelativeRect().height : mRelativeRect.height;

    // Start below any Menu/Toolbar docked to the top, and stop above any
    // StatusBar docked to the bottom, of the same parent - instead of the
    // caller having to know their combined heights and account for them by
    // hand (which otherwise either overlapped them or left a gap).
    int topInset = 0;
    int bottomInset = 0;
    if (mParent)
    {
        for (Element* sibling : mParent->getChildren())
        {
            if (!sibling->isVisible())
                continue;
            if (sibling->getType() == ElementType::Menu || sibling->getType() == ElementType::Toolbar)
                topInset = Max(topInset, rectBottom(sibling->getRelativeRect()));
            else if (sibling->getType() == ElementType::StatusBar)
                bottomInset = Max(bottomInset, parentHeight - sibling->getRelativeRect().y);
        }
    }

    int width = mExpanded ? mExpandedWidth : kHandleWidth;
    int x = (mSide == DockSide::Left) ? 0 : parentWidth - width;
    int y = topInset;
    int height = Max(0, parentHeight - topInset - bottomInset);

    setRelativeRect(IntRect(x, y, width, height));

    // Re-capture anchor margins at this rect - otherwise the next parent
    // resize would reflow against stale margins from before this call.
    setAnchors(mSide == DockSide::Left, true, mSide == DockSide::Right, true);

    if (mContent)
    {
        int contentX = (mSide == DockSide::Left) ? 0 : kHandleWidth;
        int contentY = mText.empty() ? 0 : kTitleRowHeight;
        mContent->setRelativeRect(IntRect(contentX, contentY, contentWidth(), height - contentY));
    }
}

int SidePanel::contentWidth() const
{
    return Max(0, mRelativeRect.width - kHandleWidth);
}

IntRect SidePanel::getHandleRect() const
{
    int x = (mSide == DockSide::Left) ? (mRelativeRect.width - kHandleWidth) : 0;
    return IntRect(x, 0, kHandleWidth, mRelativeRect.height);
}

void SidePanel::setExpanded(bool expanded)
{
    if (mExpanded == expanded)
        return;
    mExpanded = expanded;

    refreshInsets();
    if (mContent)
        mContent->setVisible(mExpanded);

    // A BottomPanel between the left/right SidePanels narrows/widens
    // itself based on their current width - collapsing/expanding this one
    // just changed that.
    mEnvironment->refreshDockedPanelInsets();
}

void SidePanel::toggleExpanded()
{
    setExpanded(!mExpanded);
}

void SidePanel::stackContentVertically(int padding, int gap)
{
    stackVertically(mContent, padding, gap);
}

bool SidePanel::onEvent(const Event& event)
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

void SidePanel::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    skin->drawSunkenPane(skin->getColor(DefaultColor::Face), false, true, mAbsoluteRect, &mAbsoluteClippingRect);

    if (mExpanded && !mText.empty())
    {
        Font* font = skin->getFont();
        const int fontSize = kDefaultFontSize;
        int textX = rectLeft(mAbsoluteRect) + ((mSide == DockSide::Left) ? 8 : kHandleWidth + 8);
        int textY = rectTop(mAbsoluteRect) + (kTitleRowHeight - (font ? font->getLineHeight(fontSize) : 16)) / 2;
        font->drawText(batch, mText, textX, textY, fontSize, skin->getColor(DefaultColor::ButtonText));
    }

    IntRect handleAbs = getHandleRect();
    handleAbs.x += rectLeft(mAbsoluteRect);
    handleAbs.y += rectTop(mAbsoluteRect);

    Color handleColor = mHandleHovered ? skin->getColor(DefaultColor::ActiveBorder)
                                       : skin->getColor(DefaultColor::Shadow);
    skin->draw2DRectangle(handleColor, handleAbs, &mAbsoluteClippingRect);

    // Arrow: points toward the screen edge when expanded (click to
    // collapse that way), toward the content when collapsed (click to
    // reveal it) - same idea as Unity/Godot's inspector collapse arrows.
    bool arrowPointsRight = (mSide == DockSide::Left) ? mExpanded : !mExpanded;
    float cx = static_cast<float>(handleAbs.x + handleAbs.width / 2);
    float cy = static_cast<float>(handleAbs.y + handleAbs.height / 2);
    const float s = 5.0f;
    batch->SetColor(static_cast<unsigned char>(255), 255, 255, 255);
    if (arrowPointsRight)
        batch->DrawTriangle(cx - s * 0.6f, cy - s, cx - s * 0.6f, cy + s, cx + s * 0.6f, cy);
    else
        batch->DrawTriangle(cx + s * 0.6f, cy - s, cx + s * 0.6f, cy + s, cx - s * 0.6f, cy);

    Element::draw();
}

} // namespace UI
} // namespace Aurora
