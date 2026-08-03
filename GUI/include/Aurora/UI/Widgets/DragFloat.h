#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

class EditBox;

// Unity/ImGui-style numeric field: click-and-drag horizontally scrubs the
// value (mSpeed units per pixel dragged), while a double-click opens a
// temporary embedded EditBox to type an exact value (Enter or clicking
// away commits it, matching Unity's inspector float fields). Optional
// min/max clamp. Fires DragFloatChanged.
class DragFloat : public Element
{
public:
    DragFloat(Environment* env, Element* parent, int id, const IntRect& rect);
    virtual ~DragFloat();

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    void setValue(float value);
    float getValue() const { return mValue; }

    void setRange(float min, float max); // also enables clamping
    void clearRange(); // disables clamping
    bool hasRange() const { return mHasRange; }

    void setSpeed(float unitsPerPixel) { mSpeed = unitsPerPixel; }
    float getSpeed() const { return mSpeed; }

    void setDecimals(int decimals) { mDecimals = decimals; }
    int getDecimals() const { return mDecimals; }

    bool isEditing() const { return mEditBox != nullptr; }

private:
    void beginEdit();
    void commitEdit();
    void cancelEdit();
    void notifyChanged();
    std::string formatValue() const;

    float mValue;
    float mMin;
    float mMax;
    bool mHasRange;
    float mSpeed;
    int mDecimals;

    bool mDragging;
    bool mDraggedPastThreshold;
    int mDragStartX;
    float mDragStartValue;
    bool mHovered;

    double mLastClickTime;

    EditBox* mEditBox;
    // Guards against a reentrant ElementFocusLost (fired by our own
    // setFocus(mEditBox) call inside beginEdit()) seeing mEditBox already
    // set and immediately committing/deleting it mid-focus-change - same
    // use-after-free guard ComboBox::mOpening protects against.
    bool mOpening;
};

} // namespace UI
} // namespace Aurora
