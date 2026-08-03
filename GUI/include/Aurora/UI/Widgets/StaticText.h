#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

class StaticText : public Element
{
public:
    StaticText(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void draw() override;

    void setTextAlign(TextAlign align) { mTextAlign = align; }
    TextAlign getTextAlign() const { return mTextAlign; }

private:
    TextAlign mTextAlign = TextAlign::Left;
};

} // namespace UI
} // namespace Aurora
