#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

class Button : public Element
{
public:
    // Draws a custom icon glyph instead of (or in place of) text, in the
    // button's own absolute rect. Set via setIconDraw() for toolbar-style
    // icon buttons (view-mode toggles, etc). Plain function pointer + opaque
    // userData — no std::function (heap alloc for captures, type erasure).
    using IconDrawFn = void (*)(BatchRenderer* batch, const IntRect& rect, bool pressed, bool hovered, void* userData);

    Button(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    void setPressed(bool pressed);
    bool isPressed() const { return mPressed; }

    void setPushButton(bool pushButton) { mPushButton = pushButton; }
    bool isPushButton() const { return mPushButton; }

    void setDrawBorder(bool drawBorder) { mDrawBorder = drawBorder; }
    bool isDrawingBorder() const { return mDrawBorder; }

    void setIconDraw(IconDrawFn fn, void* userData = nullptr) { mIconDraw = fn; mIconDrawUserData = userData; }

private:
    bool mPressed;
    bool mPushButton;
    bool mDrawBorder;
    bool mHovered;
    IconDrawFn mIconDraw;
    void* mIconDrawUserData;
};

} // namespace UI
} // namespace Aurora
