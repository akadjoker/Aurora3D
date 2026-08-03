#include "Aurora/UI/Widgets/Toast.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

namespace
{
const float kFadeDuration = 0.5f;

Color severityColor(ToastSeverity severity)
{
    switch (severity)
    {
        case ToastSeverity::Success: return Color(70, 160, 90, 255);
        case ToastSeverity::Warning: return Color(200, 150, 40, 255);
        case ToastSeverity::Error:   return Color(190, 70, 70, 255);
        case ToastSeverity::Info:
        default:                    return Color(0, 122, 204, 255);
    }
}
}

Toast::Toast(Environment* env, Element* parent, const IntRect& rect,
            const std::string& text, ToastSeverity severity, float duration)
    : Element(env, parent, -1, rect)
    , mSeverity(severity)
    , mRemaining(duration)
    , mDuration(duration)
{
    setType(ElementType::Toast);
    setText(text);
    setNotClipped(true); // stacks over whatever else is on screen, not clipped to a parent panel
}

bool Toast::tick(float dt)
{
    mRemaining -= dt;
    return mRemaining > 0.0f;
}

void Toast::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    unsigned char alpha = 255;
    if (mRemaining < kFadeDuration)
        alpha = static_cast<unsigned char>(Clamp(mRemaining / kFadeDuration, 0.0f, 1.0f) * 255.0f);

    Color bg = severityColor(mSeverity);
    bg.a = alpha;
    skin->draw2DRectangle(bg, mAbsoluteRect, &mAbsoluteClippingRect);

    Font* font = skin->getFont();
    const int fontSize = kDefaultFontSize;
    if (font && !mText.empty())
    {
        Color textColor(255, 255, 255, alpha);
        int textY = rectTop(mAbsoluteRect) + (mAbsoluteRect.height - font->getLineHeight(fontSize)) / 2;
        font->drawText(batch, mText, rectLeft(mAbsoluteRect) + 10, textY, fontSize, textColor);
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
