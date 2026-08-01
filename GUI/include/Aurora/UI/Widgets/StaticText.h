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
};

} // namespace UI
} // namespace Aurora
