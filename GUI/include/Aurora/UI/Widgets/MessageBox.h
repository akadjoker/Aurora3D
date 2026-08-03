#pragma once

#include "Aurora/UI/Widgets/Window.h"
#include <vector>

namespace Aurora
{
namespace UI
{

class Button;

// Bitmask of which buttons a MessageBox shows, combined with operator| -
// e.g. MessageBoxButtons::Yes | MessageBoxButtons::No.
enum class MessageBoxButtons : unsigned int
{
    None   = 0,
    Ok     = 1u << 0,
    Cancel = 1u << 1,
    Yes    = 1u << 2,
    No     = 1u << 3,
};

inline MessageBoxButtons operator|(MessageBoxButtons a, MessageBoxButtons b)
{
    return static_cast<MessageBoxButtons>(static_cast<unsigned int>(a) | static_cast<unsigned int>(b));
}

inline bool hasButton(MessageBoxButtons flags, MessageBoxButtons which)
{
    return (static_cast<unsigned int>(flags) & static_cast<unsigned int>(which)) != 0;
}

// A modal Window with a word-wrapped message and a row of Ok/Cancel/Yes/No
// buttons, centered on screen and sized to fit the text - the same "4 boxes:
// title, icon+text, buttons" layout as Irrlicht's CGUIMessageBox, ported to
// this codebase's Skin::DefaultSize::MessageBox* constants (already present
// but unused before this widget) instead of a generic word-wrap-capable
// StaticText, which doesn't exist here.
//
// Modal by construction: dims and blocks input to everything behind it via
// Window::setModal(true) (see Window.h/.cpp), closes itself when any button
// (or the title bar's X) is clicked, and fires EventType::DialogResult to
// its parent - read which button via getResult().
class MessageBox : public Window
{
public:
    MessageBox(Environment* env, Element* parent, int id, const std::string& caption,
               const std::string& message, MessageBoxButtons buttons = MessageBoxButtons::Ok);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    // Valid once EventType::DialogResult has fired (also mirrored into
    // event.mouseButton as the same enum value, cast to int).
    MessageBoxButtons getResult() const { return mResult; }

private:
    void relayout();
    void wrapMessage(int maxWidth);
    void pressButton(MessageBoxButtons which);

    Button* mOkButton;
    Button* mCancelButton;
    Button* mYesButton;
    Button* mNoButton;

    MessageBoxButtons mButtons;
    MessageBoxButtons mResult;
    std::string mMessage;
    std::vector<std::string> mWrappedLines;
    int mTextWidth;
    int mTextHeight;
};

} // namespace UI
} // namespace Aurora
