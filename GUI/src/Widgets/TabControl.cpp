#include "Aurora/UI/Widgets/TabControl.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

namespace
{
    const int kFontSize = 16;
    const int kTabTextPadding = 20;  // total left+right padding around the label
    const int kCloseBoxSize = 12;
    const int kCloseBoxMargin = 6;   // gap between label/close-box and tab edges
}

// ---------------------------------------------------------------------------
// Tab
// ---------------------------------------------------------------------------

Tab::Tab(Environment* env, Element* parent, int id, const IntRect& rect)
    : Element(env, parent, id, rect)
    , mClosable(false)
{
    setType(ElementType::Tab);
}

void Tab::draw()
{
    if (!mVisible)
        return;

    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (batch)
        applyClip(batch);

    Element::draw();
}

// ---------------------------------------------------------------------------
// TabControl
// ---------------------------------------------------------------------------

TabControl::TabControl(Environment* env, Element* parent, int id, const IntRect& rect)
    : Element(env, parent, id, rect)
    , mActiveTab(-1)
    , mTabHeight(24)
    , mHoveredClose(-1)
{
    setType(ElementType::TabControl);
    Skin* skin = mEnvironment->getSkin();
    if (skin)
        mTabHeight = skin->getSize(DefaultSize::ButtonHeight) + 2;
}

IntRect TabControl::calcTabPos() const
{
    IntRect r;
    r.x = 1;
    r.y = mTabHeight + 2;
    r.width = mRelativeRect.width - 2;
    r.height = mRelativeRect.height - r.y - 1;
    return r;
}

int TabControl::calcTabWidth(const std::string& text, bool closable) const
{
    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return kTabTextPadding;

    int w = skin->getFont()->getTextWidth(batch, text, kFontSize) + kTabTextPadding;
    if (closable)
        w += kCloseBoxSize + kCloseBoxMargin;
    return w;
}

Tab* TabControl::addTab(const std::string& text, int id, bool closable)
{
    Tab* tab = new Tab(mEnvironment, this, id, calcTabPos());
    tab->setText(text);
    tab->setClosable(closable);
    tab->setVisible(false);
    mTabs.push_back(tab);

    if (mActiveTab == -1)
    {
        mActiveTab = 0;
        tab->setVisible(true);
    }
    return tab;
}

void TabControl::removeTab(int index)
{
    if (index < 0 || index >= static_cast<int>(mTabs.size()))
        return;

    Tab* tab = mTabs[index];
    mTabs.erase(mTabs.begin() + index);
    removeChild(tab);
    delete tab;

    if (mActiveTab >= static_cast<int>(mTabs.size()))
        mActiveTab = static_cast<int>(mTabs.size()) - 1;
    if (mActiveTab >= 0)
        setActiveTab(mActiveTab);
}

void TabControl::clear()
{
    for (Tab* tab : mTabs)
    {
        removeChild(tab);
        delete tab;
    }
    mTabs.clear();
    mActiveTab = -1;
}

Tab* TabControl::getTab(int index) const
{
    if (index < 0 || index >= static_cast<int>(mTabs.size()))
        return nullptr;
    return mTabs[index];
}

bool TabControl::setActiveTab(int index)
{
    if (index < 0 || index >= static_cast<int>(mTabs.size()))
        return false;

    bool changed = (mActiveTab != index);
    mActiveTab = index;

    for (size_t i = 0; i < mTabs.size(); ++i)
        mTabs[i]->setVisible(static_cast<int>(i) == mActiveTab);

    if (changed)
    {
        Event evt;
        evt.type = EventType::TabChanged;
        evt.caller = this;
        if (mParent)
            mParent->onEvent(evt);
    }
    return true;
}

bool TabControl::setActiveTab(Tab* tab)
{
    for (size_t i = 0; i < mTabs.size(); ++i)
        if (mTabs[i] == tab)
            return setActiveTab(static_cast<int>(i));
    return false;
}

void TabControl::setTabHeight(int height)
{
    if (height < 0)
        height = 0;
    mTabHeight = height;

    IntRect r = calcTabPos();
    for (Tab* tab : mTabs)
        tab->setRelativeRect(r);
}

int TabControl::getTabAt(int x, int y) const
{
    if (y < rectTop(mAbsoluteRect) || y >= rectTop(mAbsoluteRect) + mTabHeight)
        return -1;

    int pos = rectLeft(mAbsoluteRect) + 2;
    for (size_t i = 0; i < mTabs.size(); ++i)
    {
        int w = calcTabWidth(mTabs[i]->getText(), mTabs[i]->isClosable());
        if (x >= pos && x < pos + w)
            return static_cast<int>(i);
        pos += w;
    }
    return -1;
}

int TabControl::getCloseButtonAt(int x, int y) const
{
    if (y < rectTop(mAbsoluteRect) || y >= rectTop(mAbsoluteRect) + mTabHeight)
        return -1;

    int pos = rectLeft(mAbsoluteRect) + 2;
    for (size_t i = 0; i < mTabs.size(); ++i)
    {
        int w = calcTabWidth(mTabs[i]->getText(), mTabs[i]->isClosable());
        if (mTabs[i]->isClosable())
        {
            int closeX = pos + w - kCloseBoxSize - kCloseBoxMargin / 2;
            int closeY = rectTop(mAbsoluteRect) + (mTabHeight - kCloseBoxSize) / 2;
            if (x >= closeX && x < closeX + kCloseBoxSize &&
                y >= closeY && y < closeY + kCloseBoxSize)
                return static_cast<int>(i);
        }
        pos += w;
    }
    return -1;
}

bool TabControl::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::MousePressed:
            if (isPointInside(event.mouseX, event.mouseY))
            {
                mEnvironment->setFocus(this);
                return true;
            }
            break;

        case EventType::MouseMoved:
            mHoveredClose = getCloseButtonAt(event.mouseX, event.mouseY);
            break;

        case EventType::ElementLeft:
            mHoveredClose = -1;
            break;

        case EventType::MouseReleased:
        {
            int closeIdx = getCloseButtonAt(event.mouseX, event.mouseY);
            if (closeIdx >= 0)
            {
                Tab* tab = mTabs[closeIdx];
                Event closeEvt;
                closeEvt.type = EventType::TabClosed;
                closeEvt.caller = tab;
                if (mParent)
                    mParent->onEvent(closeEvt);
                removeTab(closeIdx);
                return true;
            }

            int idx = getTabAt(event.mouseX, event.mouseY);
            if (idx >= 0)
            {
                setActiveTab(idx);
                return true;
            }
            break;
        }

        default:
            break;
    }

    return Element::onEvent(event);
}

void TabControl::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    // Body panel behind the header strip and the active tab's content.
    skin->drawSunkenPane(skin->getColor(DefaultColor::Face), true, true,
                         mAbsoluteRect, &mAbsoluteClippingRect);

    Font* font = skin->getFont();
    int pos = rectLeft(mAbsoluteRect) + 2;
    int top = rectTop(mAbsoluteRect);

    for (size_t i = 0; i < mTabs.size(); ++i)
    {
        Tab* tab = mTabs[i];
        bool closable = tab->isClosable();
        int w = calcTabWidth(tab->getText(), closable);
        IntRect headerRect(pos, top, w, mTabHeight);

        bool active = (static_cast<int>(i) == mActiveTab);
        if (active)
            skin->drawButtonPanePressed(headerRect, &mAbsoluteClippingRect);
        else
            skin->drawButtonPaneStandard(headerRect, &mAbsoluteClippingRect);

        int textAreaWidth = w - (closable ? (kCloseBoxSize + kCloseBoxMargin) : 0);
        int textW = font->getTextWidth(batch, tab->getText(), kFontSize);
        int textH = font->getLineHeight(kFontSize);
        int tx = pos + (textAreaWidth - textW) / 2;
        int ty = top + (mTabHeight - textH) / 2;
        font->drawText(batch, tab->getText(), tx, ty, kFontSize,
                       skin->getColor(DefaultColor::ButtonText));

        if (closable)
        {
            int closeX = pos + w - kCloseBoxSize - kCloseBoxMargin / 2;
            int closeY = top + (mTabHeight - kCloseBoxSize) / 2;
            bool hovered = (static_cast<int>(i) == mHoveredClose);

            // Hover backing box makes the "x" read as a button instead of a
            // stray glyph — mirrors the focused-Highlight/HighlightText pair
            // used for ComboBox, so hover here is visually consistent with it.
            if (hovered)
            {
                IntRect hoverRect(closeX - 3, closeY - 3, kCloseBoxSize + 6, kCloseBoxSize + 6);
                skin->draw2DRectangle(skin->getColor(DefaultColor::Highlight), hoverRect, &mAbsoluteClippingRect);
            }

            Color xColor = hovered ? skin->getColor(DefaultColor::HighlightText)
                                   : skin->getColor(DefaultColor::ButtonText);
            batch->SetColor(xColor.r, xColor.g, xColor.b, xColor.a);
            batch->DrawThickLine(static_cast<float>(closeX), static_cast<float>(closeY),
                                 static_cast<float>(closeX + kCloseBoxSize), static_cast<float>(closeY + kCloseBoxSize), 2.f);
            batch->DrawThickLine(static_cast<float>(closeX), static_cast<float>(closeY + kCloseBoxSize),
                                 static_cast<float>(closeX + kCloseBoxSize), static_cast<float>(closeY), 2.f);
        }

        if (active)
        {
            // Accent underline marking the selected tab (VSCode/Chrome
            // style), instead of relying only on the pressed-pane look.
            IntRect underline(pos, rectBottom(headerRect) - 2, w, 2);
            skin->draw2DRectangle(skin->getColor(DefaultColor::ActiveBorder), underline, &mAbsoluteClippingRect);
        }

        pos += w;
    }

    // Recurse into children: only the active Tab is visible.
    Element::draw();
}

} // namespace UI
} // namespace Aurora
