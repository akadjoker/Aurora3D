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
        font->drawText(batch, mText,
                       rectLeft(mAbsoluteRect) + 2,
                       rectTop(mAbsoluteRect) + 2,
                       16, textColor);
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
