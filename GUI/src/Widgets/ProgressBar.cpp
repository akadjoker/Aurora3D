#include "Aurora/UI/Widgets/ProgressBar.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"
#include <cstdio>

namespace Aurora
{
namespace UI
{

ProgressBar::ProgressBar(Environment* env, Element* parent, int id, const IntRect& rect, bool horizontal)
    : Element(env, parent, id, rect)
    , mMin(0.0f)
    , mMax(1.0f)
    , mValue(0.0f)
    , mHorizontal(horizontal)
    , mShowPercentage(true)
{
    setType(ElementType::ProgressBar);
}

void ProgressBar::setRange(float min, float max)
{
    mMin = min;
    mMax = Max(max, min);
    mValue = Clamp(mValue, mMin, mMax);
}

void ProgressBar::setValue(float value)
{
    mValue = Clamp(value, mMin, mMax);
}

void ProgressBar::setFraction(float fraction)
{
    fraction = Clamp(fraction, 0.0f, 1.0f);
    mValue = mMin + fraction * (mMax - mMin);
}

float ProgressBar::getFraction() const
{
    float range = mMax - mMin;
    return range > 0.0f ? (mValue - mMin) / range : 0.0f;
}

void ProgressBar::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    skin->drawSunkenPane(skin->getColor(DefaultColor::Window), false, true, mAbsoluteRect, &mAbsoluteClippingRect);

    float fraction = getFraction();
    if (fraction > 0.0f)
    {
        IntRect fillRect = mAbsoluteRect;
        fillRect.x += 1;
        fillRect.y += 1;
        fillRect.width -= 2;
        fillRect.height -= 2;

        if (mHorizontal)
            fillRect.width = static_cast<int>(fillRect.width * fraction);
        else
        {
            int fullHeight = fillRect.height;
            fillRect.height = static_cast<int>(fullHeight * fraction);
            fillRect.y += fullHeight - fillRect.height;
        }

        skin->draw2DRectangle(skin->getColor(DefaultColor::ActiveBorder), fillRect, &mAbsoluteClippingRect);
    }

    if (mShowPercentage)
    {
        Font* font = skin->getFont();
        const int fontSize = kDefaultFontSize;
        char buf[8];
        std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(fraction * 100.0f + 0.5f));
        int textWidth = font->getTextWidth(batch, buf, fontSize);
        int textX = alignTextX(rectLeft(mAbsoluteRect), mAbsoluteRect.width, textWidth, TextAlign::Center);
        int textY = rectTop(mAbsoluteRect) + (mAbsoluteRect.height - font->getLineHeight(fontSize)) / 2;
        font->drawText(batch, buf, textX, textY, fontSize, skin->getColor(DefaultColor::ButtonText));
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
