#include "Aurora/UI/Widgets/SidePanel.h"
#include "Aurora/UI/Widgets/EditorWorkspace.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

SidePanel::SidePanel(Environment* env, Element* parent, int id,
                     DockSide side, int expandedWidth, const std::string& title,
                     SidePanelMode mode)
    : Element(env, parent, id, IntRect(0, 0, expandedWidth, 0))
    , mSide(side)
    , mMode(mode)
    , mExpandedWidth(Max(kMinExpandedWidth, expandedWidth))
    , mExpanded(true)
    , mHandleHovered(false)
    , mResizing(false)
    , mContent(nullptr)
{
    setType(ElementType::SidePanel);
    setText(title);

    refreshInsets(); // sets rect + anchors; mContent still null, so it skips repositioning that

    int contentX = (mSide == DockSide::Left) ? 0 : handleWidth();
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

    int width = getCurrentWidth();
    int x = (mSide == DockSide::Left) ? 0 : parentWidth - width;
    int y = topInset;
    int height = Max(0, parentHeight - topInset - bottomInset);

    setRelativeRect(IntRect(x, y, width, height));

    // Re-capture anchor margins at this rect - otherwise the next parent
    // resize would reflow against stale margins from before this call.
    setAnchors(mSide == DockSide::Left, true, mSide == DockSide::Right, true);

}

void SidePanel::setRelativeRect(const IntRect& rect)
{
    Element::setRelativeRect(rect);
    if (mContent)
    {
        int contentX = (mSide == DockSide::Left) ? 0 : handleWidth();
        int contentY = mText.empty() ? 0 : kTitleRowHeight;
        mContent->setRelativeRect(IntRect(contentX, contentY, contentWidth(),
                                          Max(0, rect.height - contentY)));
    }
}

void SidePanel::setVisible(bool visible)
{
    if (mVisible == visible)
        return;
    Element::setVisible(visible);
    if (mParent && mParent->getType() == ElementType::EditorWorkspace)
        static_cast<EditorWorkspace*>(mParent)->relayout();
    else
        mEnvironment->refreshDockedPanelInsets();
}

void SidePanel::setMode(SidePanelMode mode)
{
    if (mMode == mode)
        return;
    mMode = mode;
    mResizing = false;
    requestRelayout();
}

void SidePanel::setExpandedWidth(int width)
{
    int parentWidth = mParent ? mParent->getRelativeRect().width : width;
    int maximum = Max(kMinExpandedWidth, parentWidth);
    int clamped = Clamp(width, kMinExpandedWidth, maximum);
    if (mExpandedWidth == clamped && mExpanded)
        return;
    mExpandedWidth = clamped;
    mExpanded = true;
    if (mContent)
        mContent->setVisible(true);
    requestRelayout();
}

void SidePanel::requestRelayout()
{
    if (mParent && mParent->getType() == ElementType::EditorWorkspace)
        static_cast<EditorWorkspace*>(mParent)->relayout();
    else
    {
        refreshInsets();
        mEnvironment->refreshDockedPanelInsets();
    }
}

int SidePanel::contentWidth() const
{
    return Max(0, mRelativeRect.width - handleWidth());
}

IntRect SidePanel::getHandleRect() const
{
    int width = handleWidth();
    int x = (mSide == DockSide::Left) ? (mRelativeRect.width - width) : 0;
    return IntRect(x, 0, width, mRelativeRect.height);
}

void SidePanel::setExpanded(bool expanded)
{
    if (mExpanded == expanded)
        return;
    mExpanded = expanded;

    if (mContent)
        mContent->setVisible(mExpanded);

    requestRelayout();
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
            if (mResizing)
            {
                mResizing = false;
                return true;
            }
            if (mMode == SidePanelMode::Collapsible &&
                UI::isPointInside(getHandleRect(),
                                  event.mouseX - rectLeft(mAbsoluteRect),
                                  event.mouseY - rectTop(mAbsoluteRect)))
            {
                toggleExpanded();
            }
            return true;

        case EventType::MousePressed:
            if (mMode == SidePanelMode::Resizable &&
                UI::isPointInside(getHandleRect(),
                                  event.mouseX - rectLeft(mAbsoluteRect),
                                  event.mouseY - rectTop(mAbsoluteRect)))
            {
                mEnvironment->setFocus(this);
                mResizing = true;
            }
            return true;

        case EventType::MouseMoved:
            if (mResizing)
            {
                int width = (mSide == DockSide::Left)
                    ? event.mouseX - rectLeft(mAbsoluteRect) + handleWidth() / 2
                    : rectRight(mAbsoluteRect) - event.mouseX + handleWidth() / 2;
                setExpandedWidth(width);
            }
            return true;

        case EventType::ElementFocusLost:
            mResizing = false;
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
        int textX = rectLeft(mAbsoluteRect) + ((mSide == DockSide::Left) ? 8 : handleWidth() + 8);
        int textY = rectTop(mAbsoluteRect) + (kTitleRowHeight - (font ? font->getLineHeight(fontSize) : 16)) / 2;
        font->drawText(batch, mText, textX, textY, fontSize, skin->getColor(DefaultColor::ButtonText));
    }

    IntRect handleAbs = getHandleRect();
    handleAbs.x += rectLeft(mAbsoluteRect);
    handleAbs.y += rectTop(mAbsoluteRect);

    Color handleColor = mHandleHovered ? skin->getColor(DefaultColor::ActiveBorder)
                                       : skin->getColor(DefaultColor::Shadow);
    skin->draw2DRectangle(handleColor, handleAbs, &mAbsoluteClippingRect);

    if (mMode == SidePanelMode::Resizable)
    {
        // Compact splitter grip. It resizes only this fixed slot; it never
        // moves/reparents panels like a full docking system.
        float cx = static_cast<float>(handleAbs.x + handleAbs.width / 2);
        float cy = static_cast<float>(handleAbs.y + handleAbs.height / 2);
        batch->SetColor(static_cast<unsigned char>(220), 220, 220, 255);
        for (int offset = -6; offset <= 6; offset += 6)
            batch->DrawCircle(cx, cy + static_cast<float>(offset), 1.2f, 6);
        Element::draw();
        return;
    }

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
