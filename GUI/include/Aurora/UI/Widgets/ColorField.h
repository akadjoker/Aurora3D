#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

class ColorWheelPopup; // defined in ColorField.cpp - private implementation detail

// Compact color editor: a small clickable swatch that opens a popup on
// click - a hue/saturation wheel + a value bar (+ an alpha bar), same
// "wheel + bars" model as Irrlicht's CGUIColorSelectDialog and the
// ColorPicker the user already built in BuGUI, not R/G/B/A sliders
// (cramming 4 sliders into a PropertyGrid row read as confusing clutter -
// see the git history on this file for that earlier attempt). Popup
// opens/closes the same on-demand-child way ComboBox's dropdown and
// DragFloat's edit-mode EditBox already do.
class ColorField : public Element
{
public:
    ColorField(Environment* env, Element* parent, int id, const IntRect& rect, bool useAlpha = true);
    virtual ~ColorField();

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    void setColor(const Color& c);
    Color getColor() const { return mColor; }

    bool hasAlpha() const { return mUseAlpha; }

    bool isOpen() const { return mPopup != nullptr; }
    void togglePopup();

    // Called by ColorWheelPopup when the user drags the wheel/bars - not
    // part of the public widget API, but has to be reachable from the
    // popup's translation unit.
    void onPopupColorChanged(const Color& c);

private:
    void openPopup();
    void closePopup();
    void notifyChanged();

    Color mColor;
    bool mUseAlpha;
    bool mHovered;

    ColorWheelPopup* mPopup;

    // Guards against a reentrant ElementFocusLost (fired by our own
    // setFocus(mPopup) call inside openPopup()) seeing mPopup already set
    // and immediately closing/deleting it mid-focus-change - same
    // use-after-free guard ComboBox::mOpening/DragFloat::mOpening protect
    // against.
    bool mOpening;
};

} // namespace UI
} // namespace Aurora
