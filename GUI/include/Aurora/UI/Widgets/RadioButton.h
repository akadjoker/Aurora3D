#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

// Mutually exclusive with its RadioButton siblings under the same
// immediate parent - put a set of these in one GroupBox (or any other
// container) to group them. Clicking one checks it and unchecks the rest
// of the group; clicking an already-checked one does nothing (radio
// buttons don't self-uncheck, unlike CheckBox).
class RadioButton : public Element
{
public:
    RadioButton(Environment* env, Element* parent, int id, const IntRect& rect);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    void setChecked(bool checked);
    bool isChecked() const { return mChecked; }

private:
    void uncheckSiblings();

    bool mChecked;
    bool mHovered;
};

} // namespace UI
} // namespace Aurora
