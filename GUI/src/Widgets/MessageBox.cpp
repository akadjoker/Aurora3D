#include "Aurora/UI/Widgets/MessageBox.h"
#include "Aurora/UI/Widgets/Button.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

namespace
{
const int KEY_ENTER = 257;
const int KEY_ESCAPE = 256;
const int KEY_Y = 89;
const int KEY_N = 78;
}

MessageBox::MessageBox(Environment* env, Element* parent, int id, const std::string& caption,
                       const std::string& message, MessageBoxButtons buttons)
    : Window(env, parent, id, IntRect(0, 0, 10, 10))
    , mOkButton(nullptr)
    , mCancelButton(nullptr)
    , mYesButton(nullptr)
    , mNoButton(nullptr)
    , mButtons(buttons)
    , mResult(MessageBoxButtons::None)
    , mMessage(message)
    , mTextWidth(0)
    , mTextHeight(0)
{
    setType(ElementType::MessageBox);
    setText(caption);
    setShowMinimizeButton(false);
    setResizable(false);
    relayout();
    setModal(true);
}

void MessageBox::wrapMessage(int maxWidth)
{
    mWrappedLines.clear();
    mTextWidth = 0;
    mTextHeight = 0;

    Skin* skin = mEnvironment->getSkin();
    Font* font = skin ? skin->getFont() : nullptr;
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    const int fontSize = kDefaultFontSize;

    if (!font || !batch)
    {
        mWrappedLines.push_back(mMessage);
        return;
    }

    // Split on explicit newlines first, then word-wrap each paragraph
    // against maxWidth - same two-pass approach Irrlicht's word-wrapped
    // StaticText uses internally, just done here directly since Aurora's
    // StaticText has no word-wrap mode of its own.
    size_t paraStart = 0;
    for (size_t i = 0; i <= mMessage.size(); ++i)
    {
        if (i == mMessage.size() || mMessage[i] == '\n')
        {
            std::string paragraph = mMessage.substr(paraStart, i - paraStart);
            paraStart = i + 1;

            if (paragraph.empty())
            {
                mWrappedLines.push_back("");
                continue;
            }

            std::string line;
            size_t wordStart = 0;
            for (size_t j = 0; j <= paragraph.size(); ++j)
            {
                if (j == paragraph.size() || paragraph[j] == ' ')
                {
                    std::string word = paragraph.substr(wordStart, j - wordStart);
                    wordStart = j + 1;
                    if (word.empty())
                        continue;

                    std::string candidate = line.empty() ? word : line + " " + word;
                    if (!line.empty() && font->getTextWidth(batch, candidate, fontSize) > maxWidth)
                    {
                        mWrappedLines.push_back(line);
                        line = word;
                    }
                    else
                    {
                        line = candidate;
                    }
                }
            }
            mWrappedLines.push_back(line);
        }
    }

    for (const std::string& l : mWrappedLines)
        mTextWidth = Max(mTextWidth, font->getTextWidth(batch, l, fontSize));
    mTextHeight = static_cast<int>(mWrappedLines.size()) * font->getLineHeight(fontSize);
}

void MessageBox::relayout()
{
    Skin* skin = mEnvironment->getSkin();
    if (!skin)
        return;

    const int buttonHeight = skin->getSize(DefaultSize::ButtonHeight);
    const int buttonWidth = skin->getSize(DefaultSize::ButtonWidth);
    const int titleHeight = getTitleBarHeight();
    const int buttonDistance = skin->getSize(DefaultSize::WindowButtonWidth);
    const int borderWidth = skin->getSize(DefaultSize::MessageBoxGapSpace);

    wrapMessage(skin->getSize(DefaultSize::MessageBoxMaxTextWidth));

    int textWidth = Max(mTextWidth, skin->getSize(DefaultSize::MessageBoxMinTextWidth));
    int textHeight = Clamp(mTextHeight, skin->getSize(DefaultSize::MessageBoxMinTextHeight),
                          skin->getSize(DefaultSize::MessageBoxMaxTextHeight));

    int contentWidth = textWidth + 2 * borderWidth;
    int contentHeight = textHeight + 2 * borderWidth;

    int countButtons = 0;
    if (hasButton(mButtons, MessageBoxButtons::Ok)) ++countButtons;
    if (hasButton(mButtons, MessageBoxButtons::Cancel)) ++countButtons;
    if (hasButton(mButtons, MessageBoxButtons::Yes)) ++countButtons;
    if (hasButton(mButtons, MessageBoxButtons::No)) ++countButtons;
    countButtons = Max(countButtons, 1);

    int buttonBoxWidth = countButtons * buttonWidth + 2 * borderWidth;
    if (countButtons > 1)
        buttonBoxWidth += (countButtons - 1) * buttonDistance;
    int buttonBoxHeight = buttonHeight + 2 * borderWidth;

    int msgBoxWidth = Max(contentWidth, buttonBoxWidth);
    int msgBoxHeight = titleHeight + contentHeight + buttonBoxHeight;

    int screenW = mParent ? mParent->getRelativeRect().width : msgBoxWidth;
    int screenH = mParent ? mParent->getRelativeRect().height : msgBoxHeight;
    int x = (screenW - msgBoxWidth) / 2;
    int y = (screenH - msgBoxHeight) / 2;

    setRelativeRect(IntRect(x, y, msgBoxWidth, msgBoxHeight));

    IntRect btnRect;
    btnRect.y = titleHeight + contentHeight + borderWidth;
    btnRect.height = buttonHeight;
    btnRect.width = buttonWidth;
    btnRect.x = borderWidth;
    if (contentWidth > buttonBoxWidth)
        btnRect.x += (contentWidth - buttonBoxWidth) / 2;

    auto placeButton = [&](Button*& button, bool enabled, const char* text)
    {
        if (enabled)
        {
            if (!button)
            {
                button = mEnvironment->addButton(btnRect, this, -1, text);
                if (button)
                    button->setSubElement(true);
            }
            else
            {
                button->setRelativeRect(btnRect);
            }
            btnRect.x += buttonWidth + buttonDistance;
        }
        else if (button)
        {
            delete button;
            button = nullptr;
        }
    };

    placeButton(mOkButton, hasButton(mButtons, MessageBoxButtons::Ok), skin->getDefaultText(DefaultText::MsgBoxOk));
    placeButton(mCancelButton, hasButton(mButtons, MessageBoxButtons::Cancel), skin->getDefaultText(DefaultText::MsgBoxCancel));
    placeButton(mYesButton, hasButton(mButtons, MessageBoxButtons::Yes), skin->getDefaultText(DefaultText::MsgBoxYes));
    placeButton(mNoButton, hasButton(mButtons, MessageBoxButtons::No), skin->getDefaultText(DefaultText::MsgBoxNo));
}

void MessageBox::pressButton(MessageBoxButtons which)
{
    mResult = which;
    close(); // Window::close(): fires WindowClosed, hides this window and its modal overlay

    Event evt;
    evt.type = EventType::DialogResult;
    evt.caller = this;
    evt.mouseButton = static_cast<int>(which);
    if (mParent)
        mParent->onEvent(evt);
}

bool MessageBox::onEvent(const Event& event)
{
    switch (event.type)
    {
    case EventType::ButtonClicked:
        if (event.caller == mOkButton) { pressButton(MessageBoxButtons::Ok); return true; }
        if (event.caller == mCancelButton) { pressButton(MessageBoxButtons::Cancel); return true; }
        if (event.caller == mYesButton) { pressButton(MessageBoxButtons::Yes); return true; }
        if (event.caller == mNoButton) { pressButton(MessageBoxButtons::No); return true; }
        break;

    case EventType::KeyPressed:
        if (event.keyCode == KEY_ENTER)
        {
            if (hasButton(mButtons, MessageBoxButtons::Ok)) { pressButton(MessageBoxButtons::Ok); return true; }
            if (hasButton(mButtons, MessageBoxButtons::Yes)) { pressButton(MessageBoxButtons::Yes); return true; }
        }
        else if (event.keyCode == KEY_ESCAPE)
        {
            if (hasButton(mButtons, MessageBoxButtons::Cancel)) { pressButton(MessageBoxButtons::Cancel); return true; }
            if (hasButton(mButtons, MessageBoxButtons::No)) { pressButton(MessageBoxButtons::No); return true; }
        }
        else if (event.keyCode == KEY_Y && hasButton(mButtons, MessageBoxButtons::Yes))
        {
            pressButton(MessageBoxButtons::Yes);
            return true;
        }
        else if (event.keyCode == KEY_N && hasButton(mButtons, MessageBoxButtons::No))
        {
            pressButton(MessageBoxButtons::No);
            return true;
        }
        break;

    default:
        break;
    }

    return Window::onEvent(event);
}

void MessageBox::draw()
{
    if (!mVisible)
        return;

    Window::draw();

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch || mWrappedLines.empty())
        return;
    applyClip(batch);

    Font* font = skin->getFont();
    const int fontSize = kDefaultFontSize;
    const int borderWidth = skin->getSize(DefaultSize::MessageBoxGapSpace);
    const int titleHeight = getTitleBarHeight();
    const int lineHeight = font->getLineHeight(fontSize);

    Color textColor = skin->getColor(DefaultColor::ButtonText);
    int textX = rectLeft(mAbsoluteRect) + borderWidth;
    int textY = rectTop(mAbsoluteRect) + titleHeight + borderWidth;
    for (const std::string& line : mWrappedLines)
    {
        if (!line.empty())
            font->drawText(batch, line, textX, textY, fontSize, textColor);
        textY += lineHeight;
    }
}

} // namespace UI
} // namespace Aurora
