#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

class Button : public Element
{
public:
    Button(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    void setPressed(bool pressed);
    bool isPressed() const { return mPressed; }

    void setPushButton(bool pushButton) { mPushButton = pushButton; }
    bool isPushButton() const { return mPushButton; }

    void setDrawBorder(bool drawBorder) { mDrawBorder = drawBorder; }
    bool isDrawingBorder() const { return mDrawBorder; }

private:
    bool mPressed;
    bool mPushButton;
    bool mDrawBorder;
    bool mHovered;
};

} // namespace UI
} // namespace Aurora
