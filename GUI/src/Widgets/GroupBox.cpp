#include "Aurora/UI/Widgets/GroupBox.h"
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
const int kTitlePadX = 10;
const int kTitleGap = 6;
}

GroupBox::GroupBox(Environment* env, Element* parent, int id, const IntRect& rect,
                   const std::string& title)
    : Element(env, parent, id, rect)
{
    setType(ElementType::GroupBox);
    setText(title);
}

int GroupBox::getContentTop() const
{
    Font* font = mEnvironment->getSkin() ? mEnvironment->getSkin()->getFont() : nullptr;
    int lineHeight = font ? font->getLineHeight(kFontSize) : 16;
    return lineHeight + 8;
}

void GroupBox::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    Font* font = skin->getFont();
    int titleWidth = (!mText.empty() && font) ? font->getTextWidth(batch, mText, kFontSize) : 0;
    int lineHeight = font ? font->getLineHeight(kFontSize) : 16;

    const int left = rectLeft(mAbsoluteRect);
    const int right = rectRight(mAbsoluteRect);
    const int top = rectTop(mAbsoluteRect);
    const int bottom = rectBottom(mAbsoluteRect);
    const int borderY = top + lineHeight / 2;
    const int titleX = left + kTitlePadX;

    Color line = skin->getColor(DefaultColor::Shadow);

    // Top border, broken around the title so the title straddles it.
    if (titleWidth > 0)
    {
        int gapStart = titleX - kTitleGap;
        int gapEnd = titleX + titleWidth + kTitleGap;
        if (gapStart > left)
            skin->draw2DRectangle(line, IntRect(left, borderY, gapStart - left, 1), &mAbsoluteClippingRect);
        if (gapEnd < right)
            skin->draw2DRectangle(line, IntRect(gapEnd, borderY, right - gapEnd, 1), &mAbsoluteClippingRect);
    }
    else
    {
        skin->draw2DRectangle(line, IntRect(left, borderY, right - left, 1), &mAbsoluteClippingRect);
    }

    // Left / right / bottom borders.
    skin->draw2DRectangle(line, IntRect(left, borderY, 1, bottom - borderY), &mAbsoluteClippingRect);
    skin->draw2DRectangle(line, IntRect(right - 1, borderY, 1, bottom - borderY), &mAbsoluteClippingRect);
    skin->draw2DRectangle(line, IntRect(left, bottom - 1, right - left, 1), &mAbsoluteClippingRect);

    if (titleWidth > 0)
    {
        Color textColor = mEnabled ? skin->getColor(DefaultColor::ButtonText)
                                   : skin->getColor(DefaultColor::GrayText);
        font->drawText(batch, mText, titleX, top, kFontSize, textColor);
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
