#include "Aurora/UI/Widgets/EditBox.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"
#include <cmath>

namespace Aurora
{
namespace UI
{

namespace
{
    const int kFontSize = 16;
 
    const int KEY_ESCAPE = 256;
    const int KEY_ENTER = 257;
    const int KEY_BACKSPACE = 259;
    const int KEY_DELETE = 261;
    const int KEY_RIGHT = 262;
    const int KEY_LEFT = 263;
    const int KEY_HOME = 268;
    const int KEY_END = 269;
    const int KEY_A = 65;
    const int KEY_C = 67;
    const int KEY_V = 86;
    const int KEY_X = 88;

    bool isUtf8Continuation(char c)
    {
        return (static_cast<unsigned char>(c) & 0xC0) == 0x80;
    }

    int utf8Next(const std::string& s, int pos)
    {
        if (pos >= static_cast<int>(s.size()))
            return static_cast<int>(s.size());
        ++pos;
        while (pos < static_cast<int>(s.size()) && isUtf8Continuation(s[pos]))
            ++pos;
        return pos;
    }

    int utf8Prev(const std::string& s, int pos)
    {
        if (pos <= 0)
            return 0;
        --pos;
        while (pos > 0 && isUtf8Continuation(s[pos]))
            --pos;
        return pos;
    }

    int utf8CodepointCount(const std::string& s, int byteLen)
    {
        int count = 0;
        for (int i = 0; i < byteLen; )
        {
            i = utf8Next(s, i);
            ++count;
        }
        return count;
    }
}

EditBox::EditBox(Environment* env, Element* parent, int id, const IntRect& rect, bool border)
    : Element(env, parent, id, rect)
    , mCursorPos(0)
    , mMarkBegin(0)
    , mMarkEnd(0)
    , mMax(0)
    , mBorder(border)
    , mPasswordBox(false)
    , mPasswordChar('*')
    , mMouseMarking(false)
    , mScrollOffset(0)
{
    setType(ElementType::EditBox);
}

void EditBox::setPasswordBox(bool enabled, char passwordChar)
{
    mPasswordBox = enabled;
    mPasswordChar = passwordChar;
}

std::string EditBox::displayText() const
{
    if (!mPasswordBox)
        return mText;
    // One mask char per codepoint (not per byte) so multi-byte input doesn't
    // visually inflate the masked length.
    return std::string(utf8CodepointCount(mText, static_cast<int>(mText.size())), mPasswordChar);
}

int EditBox::textWidthUpTo(int byteIndex) const
{
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    Skin* skin = mEnvironment->getSkin();
    if (!batch || !skin)
        return 0;

    if (mPasswordBox)
    {
        int cp = utf8CodepointCount(mText, byteIndex);
        return skin->getFont()->getTextWidth(batch, displayText().substr(0, cp), kFontSize);
    }
    return skin->getFont()->getTextWidth(batch, mText.substr(0, byteIndex), kFontSize);
}

int EditBox::cursorFromX(int localX) const
{
    int prevWidth = 0;
    int pos = 0;
    while (pos < static_cast<int>(mText.size()))
    {
        int next = utf8Next(mText, pos);
        int width = textWidthUpTo(next);
        int mid = (prevWidth + width) / 2;
        if (localX < mid)
            return pos;
        prevWidth = width;
        pos = next;
    }
    return static_cast<int>(mText.size());
}

void EditBox::setCursor(int pos, bool select)
{
    pos = Max(0, Min(pos, static_cast<int>(mText.size())));
    while (pos > 0 && isUtf8Continuation(mText[pos]))
        --pos;

    mCursorPos = pos;
    if (select)
        mMarkEnd = pos;
    else
        mMarkBegin = mMarkEnd = pos;
}

void EditBox::deleteSelection()
{
    int a = Min(mMarkBegin, mMarkEnd);
    int b = Max(mMarkBegin, mMarkEnd);
    if (a == b)
        return;
    mText.erase(mText.begin() + a, mText.begin() + b);
    mCursorPos = a;
    mMarkBegin = mMarkEnd = a;
}

bool EditBox::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::MousePressed:
            if (isPointInside(event.mouseX, event.mouseY))
            {
                mEnvironment->setFocus(this);
                int localX = event.mouseX - rectLeft(mAbsoluteRect) - 4 + mScrollOffset;
                setCursor(cursorFromX(localX), false);
                mMouseMarking = true;
                return true;
            }
            break;

        case EventType::MouseMoved:
            if (mMouseMarking)
            {
                int localX = event.mouseX - rectLeft(mAbsoluteRect) - 4 + mScrollOffset;
                setCursor(cursorFromX(localX), true);
                return true;
            }
            break;

        case EventType::MouseReleased:
            mMouseMarking = false;
            return true;

        case EventType::Character:
            if (event.character > 0)
            {
                if (hasSelection())
                    deleteSelection();
                if (mMax <= 0 || utf8CodepointCount(mText, static_cast<int>(mText.size())) < mMax)
                {
                    mText.insert(mText.begin() + mCursorPos, static_cast<char>(event.character));
                    ++mCursorPos;
                    mMarkBegin = mMarkEnd = mCursorPos;
                }
                return true;
            }
            break;

        case EventType::KeyPressed:
        {
            ClipboardProvider* clipboard = mEnvironment->getClipboardProvider();
            if (event.ctrl && clipboard)
            {
                if (event.keyCode == KEY_C || event.keyCode == KEY_X)
                {
                    if (hasSelection())
                    {
                        int a = Min(mMarkBegin, mMarkEnd);
                        int b = Max(mMarkBegin, mMarkEnd);
                        clipboard->setText(mText.substr(a, b - a));
                        if (event.keyCode == KEY_X)
                            deleteSelection();
                    }
                    return true;
                }
                if (event.keyCode == KEY_V)
                {
                    if (hasSelection())
                        deleteSelection();
                    std::string paste = clipboard->getText();
                    if (mMax > 0)
                    {
                        int room = mMax - utf8CodepointCount(mText, static_cast<int>(mText.size()));
                        while (room <= 0 || utf8CodepointCount(paste, static_cast<int>(paste.size())) > room)
                        {
                            if (paste.empty())
                                break;
                            paste.erase(utf8Prev(paste, static_cast<int>(paste.size())));
                        }
                    }
                    mText.insert(mCursorPos, paste);
                    mCursorPos += static_cast<int>(paste.size());
                    mMarkBegin = mMarkEnd = mCursorPos;
                    return true;
                }
                if (event.keyCode == KEY_A)
                {
                    mMarkBegin = 0;
                    mMarkEnd = static_cast<int>(mText.size());
                    mCursorPos = mMarkEnd;
                    return true;
                }
            }

            switch (event.keyCode)
            {
                case KEY_LEFT:
                    if (hasSelection())
                        setCursor(Min(mMarkBegin, mMarkEnd), false);
                    else
                        setCursor(utf8Prev(mText, mCursorPos), false);
                    break;

                case KEY_RIGHT:
                    if (hasSelection())
                        setCursor(Max(mMarkBegin, mMarkEnd), false);
                    else
                        setCursor(utf8Next(mText, mCursorPos), false);
                    break;

                case KEY_HOME:
                    setCursor(0, false);
                    break;

                case KEY_END:
                    setCursor(static_cast<int>(mText.size()), false);
                    break;

                case KEY_BACKSPACE:
                    if (hasSelection())
                        deleteSelection();
                    else if (mCursorPos > 0)
                    {
                        int prev = utf8Prev(mText, mCursorPos);
                        mText.erase(mText.begin() + prev, mText.begin() + mCursorPos);
                        mCursorPos = prev;
                        mMarkBegin = mMarkEnd = mCursorPos;
                    }
                    break;

                case KEY_DELETE:
                    if (hasSelection())
                        deleteSelection();
                    else if (mCursorPos < static_cast<int>(mText.size()))
                    {
                        int next = utf8Next(mText, mCursorPos);
                        mText.erase(mText.begin() + mCursorPos, mText.begin() + next);
                    }
                    break;

                case KEY_ENTER:
                {
                    Event evt;
                    evt.type = EventType::EditBoxEnter;
                    evt.caller = this;
                    if (mParent)
                        mParent->onEvent(evt);
                    break;
                }

                case KEY_ESCAPE:
                    mEnvironment->setFocus(nullptr);
                    break;

                default:
                    break;
            }
            return true;
        }

        default:
            break;
    }

    return Element::onEvent(event);
}

void EditBox::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    // setText() (e.g. from FileOpenDialog reflecting a picked file) writes
    // mText directly and doesn't know about cursor/mark byte offsets — clamp
    // them here so a shorter external text can't leave them pointing past
    // the end (which insert/erase would treat as undefined behavior).
    int textSize = static_cast<int>(mText.size());
    mCursorPos = Min(mCursorPos, textSize);
    mMarkBegin = Min(mMarkBegin, textSize);
    mMarkEnd = Min(mMarkEnd, textSize);

    bool focused = (mEnvironment->getFocus() == this);

    Color bgColor = focused ? skin->getColor(DefaultColor::FocusedEditable)
                           : skin->getColor(DefaultColor::Editable);
    if (mBorder)
        skin->drawSunkenPane(bgColor, true, true, mAbsoluteRect, &mAbsoluteClippingRect);
    else
        skin->draw2DRectangle(bgColor, mAbsoluteRect, &mAbsoluteClippingRect);

    Font* font = skin->getFont();
    int textY = rectTop(mAbsoluteRect) + (mAbsoluteRect.height - font->getLineHeight(kFontSize)) / 2;
    int textX = rectLeft(mAbsoluteRect) + 4;
    int availWidth = Max(1, mAbsoluteRect.width - 8);

    // Auto-scroll so the cursor is always visible — without this, text
    // longer than the box just gets clipped past the right edge, and
    // clicking in that now-empty-looking area reads as "always jumps to
    // the end" (which it does: there's nothing there to click on).
    int cursorX = textWidthUpTo(mCursorPos);
    if (cursorX - mScrollOffset > availWidth)
        mScrollOffset = cursorX - availWidth;
    if (cursorX - mScrollOffset < 0)
        mScrollOffset = cursorX;
    int totalWidth = textWidthUpTo(static_cast<int>(mText.size()));
    mScrollOffset = Max(0, Min(mScrollOffset, Max(0, totalWidth - availWidth)));

    int drawX = textX - mScrollOffset;

    if (hasSelection())
    {
        int a = Min(mMarkBegin, mMarkEnd);
        int b = Max(mMarkBegin, mMarkEnd);
        int ax = drawX + textWidthUpTo(a);
        int bx = drawX + textWidthUpTo(b);
        IntRect selRect(ax, rectTop(mAbsoluteRect) + 2, bx - ax, mAbsoluteRect.height - 4);
        skin->draw2DRectangle(skin->getColor(DefaultColor::Highlight), selRect, &mAbsoluteClippingRect);
    }

    Color textColor = skin->getColor(DefaultColor::ButtonText);
    font->drawText(batch, displayText(), drawX, textY, kFontSize, textColor);

    if (focused)
    {
        if (std::fmod(nowMs(), 1000.0) < 500.0)
        {
            int cx = drawX + cursorX;
            batch->SetColor(textColor.r, textColor.g, textColor.b, textColor.a);
            batch->DrawLine(static_cast<float>(cx), static_cast<float>(rectTop(mAbsoluteRect) + 3),
                            static_cast<float>(cx), static_cast<float>(rectBottom(mAbsoluteRect) - 3));
        }
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
