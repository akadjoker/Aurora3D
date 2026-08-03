#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

// Boolean on/off toggle, iOS/Material "pill with a sliding knob" look -
// same on/off semantics as CheckBox, just a different visual, so it's a
// separate widget (and event type) rather than a CheckBox draw-style flag.
class Switch : public Element
{
public:
    Switch(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    void setChecked(bool checked);
    bool isChecked() const { return mChecked; }

private:
    bool mChecked;
    bool mHovered;
};

} // namespace UI
} // namespace Aurora
