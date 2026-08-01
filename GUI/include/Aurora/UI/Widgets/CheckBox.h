#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

class CheckBox : public Element
{
public:
    CheckBox(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    void setChecked(bool checked);
    bool isChecked() const { return mChecked; }

    void setDrawBorder(bool drawBorder) { mDrawBorder = drawBorder; }
    bool isDrawingBorder() const { return mDrawBorder; }

private:
    bool mChecked;
    bool mDrawBorder;
    bool mHovered;
};

} // namespace UI
} // namespace Aurora
