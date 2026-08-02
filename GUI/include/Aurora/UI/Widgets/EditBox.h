#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

 
class EditBox : public Element
{
public:
    EditBox(Environment* env, Element* parent, int id, const IntRect& rect, bool border = true);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    // 0 = unlimited.
    void setMax(int max) { mMax = max; }
    int getMax() const { return mMax; }

    void setPasswordBox(bool enabled, char passwordChar = '*');
    bool isPasswordBox() const { return mPasswordBox; }

private:
    int cursorFromX(int localX) const;
    int textWidthUpTo(int byteIndex) const;
    void deleteSelection();
    bool hasSelection() const { return mMarkBegin != mMarkEnd; }
    void setCursor(int pos, bool select);
    std::string displayText() const;

    int mCursorPos;  // byte offset into mText
    int mMarkBegin;
    int mMarkEnd;
    int mMax;
    bool mBorder;
    bool mPasswordBox;
    char mPasswordChar;
    bool mMouseMarking;
    int mScrollOffset; // pixels of text scrolled out of view on the left
};

} // namespace UI
} // namespace Aurora
