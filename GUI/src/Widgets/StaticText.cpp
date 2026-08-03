#include "Aurora/UI/Widgets/StaticText.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

StaticText::StaticText(Environment* env, Element* parent, int id, const IntRect& rect)
    : Element(env, parent, id, rect)
{
    setType(ElementType::StaticText);
}

void StaticText::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    // Optional: draw background if desired (skip for now)

    if (!mText.empty())
    {
        Color textColor = mEnabled ? skin->getColor(DefaultColor::ButtonText)
                                   : skin->getColor(DefaultColor::GrayText);

        Font* font = skin->getFont();
        int textWidth = font->getTextWidth(batch, mText, kDefaultFontSize);
        int textX = alignTextX(rectLeft(mAbsoluteRect) + 2, mAbsoluteRect.width - 4, textWidth, mTextAlign);
        font->drawText(batch, mText, textX, rectTop(mAbsoluteRect) + 2, kDefaultFontSize, textColor);
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
