#include "Aurora/UI/Environment.h"
#include "Aurora/Platform/Input.h"
#include "Aurora/UI/Widgets/Button.h"
#include "Aurora/UI/Widgets/StaticText.h"
#include "Aurora/UI/Widgets/CheckBox.h"
#include "Aurora/UI/Widgets/RadioButton.h"
#include "Aurora/UI/Widgets/GroupBox.h"
#include "Aurora/UI/Widgets/Window.h"
#include "Aurora/UI/Widgets/ScrollBar.h"
#include "Aurora/UI/Widgets/Slider.h"
#include "Aurora/UI/Widgets/ProgressBar.h"
#include "Aurora/UI/Widgets/Switch.h"
#include "Aurora/UI/Widgets/DragFloat.h"
#include "Aurora/UI/Widgets/PropertyGrid.h"
#include "Aurora/UI/Widgets/VectorField.h"
#include "Aurora/UI/Widgets/ColorField.h"
#include "Aurora/UI/Widgets/ListBox.h"
#include "Aurora/UI/Widgets/TreeView.h"
#include "Aurora/UI/Widgets/ComboBox.h"
#include "Aurora/UI/Widgets/TabControl.h"
#include "Aurora/UI/Widgets/EditBox.h"
#include "Aurora/UI/Widgets/FileOpenDialog.h"
#include "Aurora/UI/Widgets/FileListView.h"
#include "Aurora/UI/Widgets/Image.h"
#include "Aurora/UI/Widgets/Toolbar.h"
#include "Aurora/UI/Widgets/ContextMenu.h"
#include "Aurora/UI/Widgets/Menu.h"
#include "Aurora/UI/Widgets/Toast.h"
#include "Aurora/UI/Widgets/SidePanel.h"
#include "Aurora/UI/Widgets/MessageBox.h"
#include "Aurora/UI/Widgets/Timeline.h"
#include "Aurora/UI/Widgets/Timer.h"
#include "Aurora/UI/Widgets/CircularDial.h"
#include "Aurora/UI/Widgets/StatusBar.h"
#include "Aurora/UI/Widgets/Panel.h"
#include "Aurora/UI/Widgets/BottomPanel.h"
#include "Aurora/UI/Widgets/EditorWorkspace.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

namespace
{
// Relative front-to-back ordering within "chrome" (see bringChromeToFront())
// - higher sorts on top. A docked SidePanel can visually overlap a corner
// of the Toolbar/StatusBar it sits alongside; without an explicit priority,
// which one "wins" there depended on undefined sibling order.
//
// Menu sits above Toolbar/StatusBar (not just "at the same level" as one
// might assume from them all being top bars): a Menu's open dropdown is a
// ContextMenu parented under the Menu itself, so it draws as part of the
// Menu's own subtree, in the Menu's z-order slot - if Toolbar drew after
// (in front of) Menu, its background would paint over an open dropdown
// wherever they overlap. A standalone ContextMenu (e.g. a window's
// right-click menu, not nested under a Menu) sits above everything else in
// this group since it must show over whatever bar/panel opened it too.
int chromePriority(ElementType type)
{
    switch (type)
    {
        case ElementType::SidePanel:   return 0;
        case ElementType::BottomPanel: return 0;
        case ElementType::Toolbar:     return 1;
        case ElementType::StatusBar:   return 1;
        case ElementType::Menu:        return 2;
        case ElementType::ContextMenu: return 3;
        default:                       return -1; // not chrome
    }
}
}

Environment::Environment(BatchRenderer* batch, int screenWidth, int screenHeight)
    : mBatch(batch)
    , mRoot(nullptr)
    , mSkin(nullptr)
    , mFocus(nullptr)
    , mHovered(nullptr)
    , mHoverStartMs(0.0)
    , mEventReceiver(nullptr)
    , mClipboard(nullptr)
    , mScreenWidth(screenWidth)
    , mScreenHeight(screenHeight)
    , mLastMouseX(-1)
    , mLastMouseY(-1)
    , mLeftMouseDown(false)
    , mSuppressReleaseFor(nullptr)
{
}

Environment::~Environment()
{
    shutdown();
}

bool Environment::init(SkinType skinType)
{
    if (!mBatch)
        return false;

    mSkin = new Skin(skinType, mBatch);
    mRoot = new Element(this, nullptr, -1, IntRect(0, 0, mScreenWidth, mScreenHeight));
    return true;
}

void Environment::shutdown()
{
    delete mRoot;
    mRoot = nullptr;
    delete mSkin;
    mSkin = nullptr;
    mFocus = nullptr;
    mHovered = nullptr;
}

void Environment::setScreenSize(int width, int height)
{
    mScreenWidth = width;
    mScreenHeight = height;
    if (!mRoot)
        return;

    mRoot->setRelativeRect(IntRect(0, 0, width, height));
    mRoot->updateAbsolutePosition();

    // Menu/Toolbar dock full-width along the top and only size themselves
    // to the parent's width once, at construction - re-stretch them here,
    // or they'd stay stuck at whatever width the window had when they
    // were created (e.g. cut short after a resize to a wider window).
    for (Element* child : mRoot->getChildren())
    {
        if (child->getType() == ElementType::Menu || child->getType() == ElementType::Toolbar)
        {
            IntRect r = child->getRelativeRect();
            child->setRelativeRect(IntRect(r.x, r.y, width, r.height));
        }
        else if (child->getType() == ElementType::Window)
        {
         
            Window* win = static_cast<Window*>(child);
            IntRect r = child->getRelativeRect();
            int w = Min(win->getPreferredWidth(), width);
            int h = Min(win->getPreferredHeight(), height);
            int x = Clamp(r.x, 0, Max(0, width - w));
            int y = Clamp(r.y, 0, Max(0, height - h));
            if (x != r.x || y != r.y || w != r.width || h != r.height)
                child->setRelativeRect(IntRect(x, y, w, h));
        }
        else if (child->getType() == ElementType::EditorWorkspace)
            static_cast<EditorWorkspace*>(child)->refreshWorkspaceRect();
    }
}

void Environment::update(float dt)
{
    if (mRoot)
        mRoot->update(dt);

    bool anyRemoved = false;
    for (size_t i = 0; i < mToasts.size();)
    {
        if (mToasts[i]->tick(dt))
        {
            ++i;
        }
        else
        {
            delete mToasts[i];
            mToasts.erase(mToasts.begin() + i);
            anyRemoved = true;
        }
    }
    if (anyRemoved)
        relayoutToasts();
}

void Environment::processEvents(float dt)
{
    Vec2 mousePos = Input::GetMousePosition();
    onMouseMove(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y));

    if (Input::IsMousePressed(LEFT))
        onMousePressed(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y), 0);
    if (Input::IsMouseReleased(LEFT))
        onMouseReleased(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y), 0);

    if (Input::IsMousePressed(RIGHT))
        onMousePressed(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y), 1);
    if (Input::IsMouseReleased(RIGHT))
        onMouseReleased(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y), 1);

    float wheel = Input::GetMouseWheelMoveV();
    if (wheel != 0.0f)
        onMouseWheel(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y), static_cast<int>(wheel));

    // Text input (EditBox) - GetCharPressed() pops one queued UTF-8 byte at a
    // time, in original order, so multi-byte characters reassemble correctly
    // on the receiving EditBox.
    int ch;
    while ((ch = Input::GetCharPressed()) != 0)
        onCharacter(ch);

    // Navigation/editing keys used by EditBox and ListBox. Holding a key
    // must keep firing onKeyPressed (standard text-field repeat), not just
    // once on the initial press-down transition.
    static const KeyCode kGuiKeys[] = {
        KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_HOME, KEY_END,
        KEY_BACKSPACE, KEY_DELETE, KEY_ENTER, KEY_ESCAPE, KEY_SPACE,
        KEY_A, KEY_C, KEY_V, KEY_X
    };
    const int kGuiKeyCount = sizeof(kGuiKeys) / sizeof(kGuiKeys[0]);
    static float sKeyHeldTime[kGuiKeyCount] = {};
    const float kRepeatDelay = 0.4f;
    const float kRepeatRate = 0.04f;

    bool ctrlHeld = Input::IsKeyDown(KEY_LEFT_CONTROL) || Input::IsKeyDown(KEY_RIGHT_CONTROL);

    for (int i = 0; i < kGuiKeyCount; ++i)
    {
        KeyCode key = kGuiKeys[i];
        if (Input::IsKeyPressed(key))
        {
            onKeyPressed(static_cast<int>(key), ctrlHeld);
            sKeyHeldTime[i] = 0.0f;
        }
        else if (Input::IsKeyDown(key))
        {
            sKeyHeldTime[i] += dt;
            if (sKeyHeldTime[i] >= kRepeatDelay)
            {
                float over = sKeyHeldTime[i] - kRepeatDelay;
                if (over >= kRepeatRate)
                {
                    onKeyPressed(static_cast<int>(key), ctrlHeld);
                    sKeyHeldTime[i] = kRepeatDelay + (over - kRepeatRate);
                }
            }
        }
        else
        {
            sKeyHeldTime[i] = 0.0f;
        }
    }
}

void Environment::showToast(const std::string& text, ToastSeverity severity, float duration)
{
    if (!mRoot)
        return;

    Skin* skin = mSkin;
    Font* font = skin ? skin->getFont() : nullptr;
    const int fontSize = kDefaultFontSize;
    int textWidth = font ? font->getTextWidth(mBatch, text, fontSize) : 100;
    int w = Clamp(textWidth + 20, 160, 400);
    int h = (font ? font->getLineHeight(fontSize) : 16) + 16;

    // y is finalized by relayoutToasts() right below - this is just a
    // placeholder position at construction time.
    Toast* toast = new Toast(this, mRoot, IntRect(mScreenWidth - w - 12, mScreenHeight - h - 12, w, h),
                             text, severity, duration);
    mToasts.push_back(toast);
    relayoutToasts();
}

void Environment::relayoutToasts()
{
    int y = mScreenHeight - 12;
    // Iterate newest-last (mToasts.back() is the most recent) so the
    // newest one sits at the bottom of the stack and older ones get
    // pushed upward - matches most toast/notification UX conventions.
    for (auto it = mToasts.rbegin(); it != mToasts.rend(); ++it)
    {
        Toast* toast = *it;
        IntRect r = toast->getRelativeRect();
        y -= r.height;
        toast->setRelativeRect(IntRect(mScreenWidth - r.width - 12, y, r.width, r.height));
        y -= 8; // gap between stacked toasts
    }
}

void Environment::drawAll()
{
  
    bringChromeToFront();

    if (mRoot)
        mRoot->draw();

    drawTooltip();

    // Every widget sets its own clip rect before drawing; clear it after the
    // whole tree so it doesn't leak into whatever's drawn next (3D scene,
    // another HUD pass, ...).
    if (mBatch)
        mBatch->ClearClipRect();
}

void Environment::drawTooltip()
{
    const double kTooltipDelayMs = 500.0;

    if (!mHovered || !mSkin || !mBatch)
        return;
    if (nowMs() - mHoverStartMs < kTooltipDelayMs)
        return;

    std::string hint = mHovered->getHintAt(mLastMouseX, mLastMouseY);
    if (hint.empty())
        return;

    // Skin::draw2DRectangle()/Font::drawText() don't set the clip rect
    // themselves - they trust whatever the last-drawn widget's applyClip()
    // left active in the batch. Reset it here, or the tooltip silently
    // inherits some arbitrary widget's (much narrower) clip and gets
    // scissored away near the cursor instead of drawing on top of everything.
    mBatch->ClearClipRect();

    Font* font = mSkin->getFont();
    if (!font)
        return;

    const int fontSize = kDefaultFontSize;
    const int paddingX = 6;
    const int paddingY = 4;
    int textW = font->getTextWidth(mBatch, hint, fontSize);
    int textH = font->getLineHeight(fontSize);

    IntRect box(mLastMouseX + 12, mLastMouseY + 16, textW + paddingX * 2, textH + paddingY * 2);
    // Keep it fully on-screen - flip left/up if it would run off the
    // right/bottom edge, same idea as ComboBox/ContextMenu/ColorField's
    // own popups.
    if (rectRight(box) > mScreenWidth)
        box.x = mLastMouseX - 12 - box.width;
    if (rectBottom(box) > mScreenHeight)
        box.y = mLastMouseY - 16 - box.height;

    mSkin->draw2DRectangle(mSkin->getColor(DefaultColor::TooltipBackground), box, nullptr);
    font->drawText(mBatch, hint, box.x + paddingX, box.y + paddingY, fontSize, mSkin->getColor(DefaultColor::Tooltip));
}

void Environment::onMouseMove(int x, int y)
{
    if (!mRoot)
        return;

    Element* hovered = getElementAt(x, y, mRoot);
    Element* logicalHovered = getLogicalHovered(hovered);
    if (logicalHovered != mHovered)
    {
        if (mHovered)
            sendHoverLeave(mHovered);
        if (logicalHovered)
            sendHoverEnter(logicalHovered);
        mHovered = logicalHovered;
        mHoverStartMs = nowMs();
    }

    if (x != mLastMouseX || y != mLastMouseY)
    {
        Event moveEvent;
        moveEvent.type = EventType::MouseMoved;
        moveEvent.mouseX = x;
        moveEvent.mouseY = y;

        bool consumed = false;
        if (mFocus)
        {
            moveEvent.caller = mFocus;
            consumed = mFocus->onEvent(moveEvent);
        }

        if (!consumed && mHovered && mHovered != mFocus)
        {
            moveEvent.caller = mHovered;
            mHovered->onEvent(moveEvent);
        }

        mLastMouseX = x;
        mLastMouseY = y;
    }
}

void Environment::onMousePressed(int x, int y, int button)
{
    if (!mRoot)
        return;

    Element* hovered = getElementAt(x, y, mRoot);
    if (hovered)
        setFocus(hovered);
    else
        setFocus(nullptr);

    // Clicking *anywhere* inside a Window (a button, a blank client-area
    // spot, not just the title bar) must raise it above any other window it
    // overlaps - Window::onEvent() only does this itself for title-bar drag/
    // resize presses, since a click on a child widget is consumed by that
    // child and never reaches the Window's own onEvent(). Walk up from
    // whatever was actually hit to its nearest Window/MessageBox ancestor
    // (if any) and bring that to the front of its own parent instead.
    for (Element* w = hovered; w; w = w->getParent())
    {
        if (w->getType() == ElementType::Window || w->getType() == ElementType::MessageBox)
        {
            if (w->getParent())
                w->getParent()->bringToFront(w);
            break;
        }
    }

    Event pressEvent;
    pressEvent.type = EventType::MousePressed;
    pressEvent.mouseX = x;
    pressEvent.mouseY = y;
    pressEvent.mouseButton = button;

    pressEvent.caller = hovered;
    Element* focusBeforeCallbacks = mFocus;
    dispatchCallbacks(pressEvent);

    if (mFocus != focusBeforeCallbacks)
    {
        // A callback (e.g. right-click opening a context menu) already
        // fully handled this press by changing focus - don't also deliver
        // it to whatever is now focused (see mSuppressReleaseFor).
        mSuppressReleaseFor = mFocus;
        if (button == 0)
            mLeftMouseDown = true;
        return;
    }

    if (mFocus)
    {
        pressEvent.caller = mFocus;
        if (mFocus->onEvent(pressEvent))
            return;
    }

    if (mHovered && mHovered != mFocus)
    {
        pressEvent.caller = mHovered;
        mHovered->onEvent(pressEvent);
    }

    if (button == 0)
        mLeftMouseDown = true;
}

void Environment::onMouseReleased(int x, int y, int button)
{
    if (!mRoot)
        return;

    if (mFocus && mFocus == mSuppressReleaseFor)
    {
        mSuppressReleaseFor = nullptr;
        if (button == 0)
            mLeftMouseDown = false;
        return;
    }
    mSuppressReleaseFor = nullptr;

    Event releaseEvent;
    releaseEvent.type = EventType::MouseReleased;
    releaseEvent.mouseX = x;
    releaseEvent.mouseY = y;
    releaseEvent.mouseButton = button;

    if (mFocus)
    {
        releaseEvent.caller = mFocus;
        if (mFocus->onEvent(releaseEvent))
        {
            if (button == 0)
                mLeftMouseDown = false;
            return;
        }
    }

    Element* hovered = getElementAt(x, y, mRoot);
    if (hovered && hovered != mFocus)
    {
        releaseEvent.caller = hovered;
        hovered->onEvent(releaseEvent);
    }

    if (button == 0)
        mLeftMouseDown = false;
}

void Environment::onMouseWheel(int x, int y, int delta)
{
    if (!mRoot)
        return;

    Event wheelEvent;
    wheelEvent.type = EventType::MouseWheel;
    wheelEvent.mouseX = x;
    wheelEvent.mouseY = y;
    wheelEvent.mouseWheel = delta;

    if (mFocus)
    {
        wheelEvent.caller = mFocus;
        if (mFocus->onEvent(wheelEvent))
            return;
    }

    Element* hovered = getElementAt(x, y, mRoot);
    if (hovered && hovered != mFocus)
    {
        wheelEvent.caller = hovered;
        hovered->onEvent(wheelEvent);
    }
}

void Environment::onKeyPressed(int keyCode, bool ctrl)
{
    if (mFocus)
    {
        Event evt;
        evt.type = EventType::KeyPressed;
        evt.keyCode = keyCode;
        evt.ctrl = ctrl;
        evt.caller = mFocus;
        mFocus->onEvent(evt);
    }
}

void Environment::onKeyReleased(int keyCode)
{
    if (mFocus)
    {
        Event evt;
        evt.type = EventType::KeyReleased;
        evt.keyCode = keyCode;
        evt.caller = mFocus;
        mFocus->onEvent(evt);
    }
}

void Environment::onCharacter(int character)
{
    if (mFocus)
    {
        Event evt;
        evt.type = EventType::Character;
        evt.character = character;
        evt.caller = mFocus;
        mFocus->onEvent(evt);
    }
}

Element* Environment::getElementById(int id) const
{
    if (id < 0)
        return nullptr;

    std::vector<Element*> stack;
    stack.push_back(mRoot);
    while (!stack.empty())
    {
        Element* element = stack.back();
        stack.pop_back();
        if (element->getId() == id)
            return element;
        const std::vector<Element*>& children = element->getChildren();
        for (Element* child : children)
            stack.push_back(child);
    }
    return nullptr;
}

Element* Environment::getElementAt(int x, int y, Element* root)
{
    if (!root || !root->isVisible() || !root->isEnabled())
        return nullptr;

    // Drawing is clipped against this same rectangle. Without applying it
    // to hit-testing too, an overflowing child remains clickable in the
    // invisible part outside its parent. Not-clipped popups already have
    // their clipping rect set to their complete absolute rect.
    if (root != mRoot && !UI::isPointInside(root->getAbsoluteClippingRect(), x, y))
        return nullptr;

    // Traverse children in reverse (top-most first)
    const std::vector<Element*>& children = root->getChildren();
    for (auto it = children.rbegin(); it != children.rend(); ++it)
    {
        Element* found = getElementAt(x, y, *it);
        if (found)
            return found;
    }

    if (root != mRoot && root->isPointInside(x, y))
        return root;

    return nullptr;
}

bool Environment::setFocus(Element* element)
{
    if (element == mFocus)
        return true;

    Element* oldFocus = mFocus;

    // Publish the transition before notifying the old element. FocusLost
    // handlers are allowed to close/delete editors and popups; leaving the
    // old pointer in mFocus makes removeFocus() recursively notify an object
    // that is already being closed.
    mFocus = nullptr;

    if (oldFocus)
    {
        Event evt;
        evt.type = EventType::ElementFocusLost;
        evt.caller = oldFocus;
        evt.related = element;
        oldFocus->onEvent(evt);
    }

    // A FocusLost handler may deliberately choose a different focus. Do
    // not overwrite that nested decision. Also reject a requested element
    // that was deleted by the handler while the event was in flight.
    if (mFocus)
        return true;
    mFocus = containsElement(element) ? element : nullptr;

    if (mFocus)
    {
        Event evt;
        evt.type = EventType::ElementFocused;
        evt.caller = mFocus;
        evt.related = containsElement(oldFocus) ? oldFocus : nullptr;
        mFocus->onEvent(evt);
    }

    // Menu bars and open context menus must stay on top of regular widgets
    // (windows, buttons, etc.) even when those widgets gain focus.
    bringChromeToFront();

    return true;
}

void Environment::bringChromeToFront()
{
    if (!mRoot)
        return;

    // Chrome (Menu/Toolbar/StatusBar/SidePanel/ContextMenu) always renders
    // above regular content - a dragged Window (or anything else a caller
    // parents at root level) must never be able to cover it. Re-applied
    // every frame (called from drawAll(), and again from setFocus() so a
    // focus change can't un-cover it either), not just once at construction.
    //
    // Applied in ascending chromePriority() tiers - bringToFront() pushes
    // to the very end of the sibling list, so whichever tier is processed
    // last ends up topmost. A snapshot copy of the children, not a
    // reference to the live list: bringToFront() mutates mRoot's children
    // (erase+push_back) as we go, and mutating a vector while range-for
    // iterating it directly is undefined behavior.
    std::vector<Element*> children = mRoot->getChildren();
    for (int priority = 0; priority <= 3; ++priority)
    {
        for (Element* child : children)
        {
            if (chromePriority(child->getType()) == priority)
                mRoot->bringToFront(child);
        }
    }

    // Toasts always render above everything else, same reasoning as
    // Irrlicht's tooltip-to-front-every-frame (see drawAll()'s own
    // comment) - newest-on-top-of-stack order preserved since mToasts is
    // walked in its own (already-newest-last) order.
    for (Toast* toast : mToasts)
        mRoot->bringToFront(toast);
}

bool Environment::removeFocus(Element* element)
{
    if (mFocus == element)
        return setFocus(nullptr);
    return false;
}

Element* Environment::getLogicalHovered(Element* element) const
{
    while (element && element->isSubElement())
        element = element->getParent();
    return element;
}

bool Environment::onGuiEvent(const Event& event)
{
    bool handled = dispatchCallbacks(event);

    if (mEventReceiver && mEventReceiver->onEvent(event))
        handled = true;

    return handled;
}

bool Environment::dispatchCallbacks(const Event& event)
{
    bool handled = false;
    int id = event.caller ? event.caller->getId() : -1;
    if (id >= 0)
    {
        // A callback may register another callback, which can reallocate
        // mCallbacks. New registrations start with the next event.
        const std::vector<CallbackEntry> callbacks = mCallbacks;
        for (const CallbackEntry& entry : callbacks)
        {
            if (entry.id == id && entry.type == event.type)
            {
                entry.callback(event, entry.userdata);
                handled = true;

                // A callback is also allowed to remove the caller. Do not
                // pass a dangling event.caller to subsequent callbacks.
                if (event.caller && !containsElement(event.caller))
                    break;
            }
        }
    }
    return handled;
}

bool Environment::containsElement(const Element* element) const
{
    if (!element || !mRoot)
        return false;

    std::vector<const Element*> stack;
    stack.push_back(mRoot);
    while (!stack.empty())
    {
        const Element* current = stack.back();
        stack.pop_back();
        if (current == element)
            return true;
        for (Element* child : current->getChildren())
            stack.push_back(child);
    }
    return false;
}

void Environment::onElementDestroyed(Element* element)
{
    // Destruction must not emit focus/hover events: virtual dispatch is no
    // longer safe once a derived destructor has started. Just invalidate
    // the environment's non-owning references.
    if (mFocus == element)
        mFocus = nullptr;
    if (mHovered == element)
        mHovered = nullptr;
    if (mSuppressReleaseFor == element)
        mSuppressReleaseFor = nullptr;
}

void Environment::on(int id, EventType type, EventCallback callback, void* userdata)
{
    mCallbacks.push_back({id, type, callback, userdata});
}

void Environment::sendHoverLeave(Element* element)
{
    Event evt;
    evt.type = EventType::ElementLeft;
    evt.caller = element;
    element->onEvent(evt);
}

void Environment::sendHoverEnter(Element* element)
{
    Event evt;
    evt.type = EventType::ElementHovered;
    evt.caller = element;
    element->onEvent(evt);
}

Button* Environment::addButton(const IntRect& rect, Element* parent, int id,
                                const std::string& text)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    Button* button = new Button(this, p, id, rect);
    button->setText(text);
    return button;
}

StaticText* Environment::addStaticText(const std::string& text, const IntRect& rect,
                                       Element* parent, int id)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    StaticText* st = new StaticText(this, p, id, rect);
    st->setText(text);
    return st;
}

CheckBox* Environment::addCheckBox(const IntRect& rect, Element* parent, int id,
                                    const std::string& text)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    CheckBox* cb = new CheckBox(this, p, id, rect);
    cb->setText(text);
    return cb;
}

RadioButton* Environment::addRadioButton(const IntRect& rect, Element* parent, int id,
                                         const std::string& text)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    RadioButton* rb = new RadioButton(this, p, id, rect);
    rb->setText(text);
    return rb;
}

GroupBox* Environment::addGroupBox(const IntRect& rect, Element* parent, int id,
                                   const std::string& title)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    return new GroupBox(this, p, id, rect, title);
}

Window* Environment::addWindow(const std::string& text, const IntRect& rect,
                                Element* parent, int id, bool modal)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    Window* win = new Window(this, p, id, rect);
    win->setText(text);
    win->setModal(modal);
    return win;
}

ScrollBar* Environment::addScrollBar(const IntRect& rect, bool horizontal,
                                      Element* parent, int id)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    ScrollBar* sb = new ScrollBar(this, p, id, rect, horizontal);
    return sb;
}

Slider* Environment::addSlider(const IntRect& rect, bool horizontal, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    return new Slider(this, p, id, rect, horizontal);
}

ProgressBar* Environment::addProgressBar(const IntRect& rect, bool horizontal, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    return new ProgressBar(this, p, id, rect, horizontal);
}

Switch* Environment::addSwitch(const IntRect& rect, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    return new Switch(this, p, id, rect);
}

DragFloat* Environment::addDragFloat(const IntRect& rect, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    return new DragFloat(this, p, id, rect);
}

PropertyGrid* Environment::addPropertyGrid(const IntRect& rect, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    return new PropertyGrid(this, p, id, rect);
}

VectorField* Environment::addVectorField(const IntRect& rect, int componentCount, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    return new VectorField(this, p, id, rect, componentCount);
}

ColorField* Environment::addColorField(const IntRect& rect, bool useAlpha, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    return new ColorField(this, p, id, rect, useAlpha);
}

ListBox* Environment::addListBox(const IntRect& rect, Element* parent,
                                  int id, bool drawBack)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    ListBox* lb = new ListBox(this, p, id, rect, true, drawBack);
    return lb;
}

TreeView* Environment::addTreeView(const IntRect& rect, Element* parent, int id, bool drawBack)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    return new TreeView(this, p, id, rect, drawBack);
}

ComboBox* Environment::addComboBox(const IntRect& rect, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    ComboBox* cb = new ComboBox(this, p, id, rect);
    return cb;
}

TabControl* Environment::addTabControl(const IntRect& rect, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    TabControl* tc = new TabControl(this, p, id, rect);
    return tc;
}

EditBox* Environment::addEditBox(const IntRect& rect, Element* parent, int id,
                                 const std::string& text, bool border)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    EditBox* eb = new EditBox(this, p, id, rect, border);
    eb->setText(text);
    return eb;
}

FileOpenDialog* Environment::addFileOpenDialog(const std::string& title, Element* parent,
                                               int id, const std::string& startDir)
{
    if (!mRoot)
        return nullptr;

    if (!startDir.empty())
        FileSystem::getSingleton().setWorkingDirectory(startDir);

    Element* p = parent ? parent : mRoot;
    const IntRect& parentRect = p->getAbsoluteRect();

    const int FOD_WIDTH = 460;
    const int FOD_HEIGHT = 360;
    IntRect rect((parentRect.width - FOD_WIDTH) / 2, (parentRect.height - FOD_HEIGHT) / 2,
                FOD_WIDTH, FOD_HEIGHT);

    FileOpenDialog* dlg = new FileOpenDialog(this, p, id, rect);
    dlg->setText(title);
    return dlg;
}

FileOpenDialog* Environment::addSelectFolderDialog(const std::string& title, Element* parent,
                                                   int id, const std::string& startDir)
{
    FileOpenDialog* dlg = addFileOpenDialog(title, parent, id, startDir);
    if (dlg)
        dlg->setFolderMode(true);
    return dlg;
}

FileOpenDialog* Environment::addImageOpenDialog(const std::string& title, Element* parent,
                                                int id, const std::string& startDir)
{
    FileOpenDialog* dlg = addFileOpenDialog(title, parent, id, startDir);
    if (dlg)
        dlg->setShowPreview(true);
    return dlg;
}

FileListView* Environment::addFileListView(const IntRect& rect, Element* parent, int id, bool drawBack)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    return new FileListView(this, p, id, rect, drawBack);
}

Image* Environment::addImage(const IntRect& rect, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    return new Image(this, p, id, rect);
}

void Environment::refreshDockedPanelInsets()
{
    if (!mRoot)
        return;
    // SidePanel first - BottomPanel::refreshInsets() reads their current
    // width to narrow itself between them.
    for (Element* child : mRoot->getChildren())
    {
        if (child->getType() == ElementType::SidePanel)
            static_cast<SidePanel*>(child)->refreshInsets();
    }
    for (Element* child : mRoot->getChildren())
    {
        if (child->getType() == ElementType::BottomPanel)
            static_cast<BottomPanel*>(child)->refreshInsets();
        else if (child->getType() == ElementType::EditorWorkspace)
            static_cast<EditorWorkspace*>(child)->refreshWorkspaceRect();
    }
}

Toolbar* Environment::addToolbar(Element* parent, int id)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    Toolbar* toolbar = new Toolbar(this, p, id);
    refreshDockedPanelInsets();
    return toolbar;
}

ContextMenu* Environment::addContextMenu(const IntRect& rect, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    return new ContextMenu(this, p, id, rect, true, true);
}

Menu* Environment::addMenu(Element* parent, int id)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot;
    IntRect rect(0, 0, p->getAbsoluteRect().width, 0);
    Menu* menu = new Menu(this, p, id, rect);
    refreshDockedPanelInsets();
    return menu;
}

IntRect Environment::getWorkspaceRect() const
{
    int left = 0, top = 0, right = mScreenWidth, bottom = mScreenHeight;
    if (mRoot)
    {
        for (Element* child : mRoot->getChildren())
        {
            if (!child->isVisible())
                continue;
            if (child->getType() == ElementType::Menu || child->getType() == ElementType::Toolbar)
                top = Max(top, rectBottom(child->getRelativeRect()));
            else if (child->getType() == ElementType::StatusBar || child->getType() == ElementType::BottomPanel)
                bottom = Min(bottom, child->getRelativeRect().y);
            else if (child->getType() == ElementType::SidePanel)
            {
                const SidePanel* side = static_cast<const SidePanel*>(child);
                if (side->getDockSide() == DockSide::Left)
                    left = Max(left, rectRight(child->getRelativeRect()));
                else
                    right = Min(right, child->getRelativeRect().x);
            }
        }
    }
    return IntRect(left, top, Max(0, right - left), Max(0, bottom - top));
}

void Environment::tileWindows()
{
    if (!mRoot)
        return;

    std::vector<Window*> windows;
    for (Element* child : mRoot->getChildren())
    {
        if (child->getType() == ElementType::Window && child->isVisible())
        {
            Window* win = static_cast<Window*>(child);
            if (!win->isMinimized())
                windows.push_back(win);
        }
    }
    if (windows.empty())
        return;

    IntRect workspace = getWorkspaceRect();
    int count = static_cast<int>(windows.size());
    int columns = 1;
    while (columns * columns < count)
        ++columns;
    int rows = (count + columns - 1) / columns;
    int cellW = workspace.width / columns;
    int cellH = workspace.height / rows;

    for (int i = 0; i < count; ++i)
    {
        int col = i % columns;
        int row = i / columns;
        windows[i]->setRelativeRect(IntRect(workspace.x + col * cellW, workspace.y + row * cellH, cellW, cellH));
    }
}

void Environment::minimizeAllWindows()
{
    if (!mRoot)
        return;

    std::vector<Window*> windows;
    for (Element* child : mRoot->getChildren())
    {
        if (child->getType() == ElementType::Window && child->isVisible())
            windows.push_back(static_cast<Window*>(child));
    }
    if (windows.empty())
        return;

    // Old Windows 3.x/Program Manager (and Delphi's MDI) style: minimized
    // windows don't just collapse in place - they line up left-to-right
    // along the bottom of the workspace as a row of title-bar-only
    // "icons", wrapping into a new row above when one fills up, instead of
    // piling up on top of each other whenever they started at similar
    // positions.
    IntRect workspace = getWorkspaceRect();
    const int iconWidth = 160;
    const int gap = 4;
    int titleBarHeight = windows[0]->getTitleBarHeight();

    int col = 0;
    int row = 0;
    for (Window* win : windows)
    {
        win->setMinimized(true); // snapshots its pre-cascade rect for later restore

        int x = workspace.x + col * (iconWidth + gap);
        if (col > 0 && x + iconWidth > workspace.x + workspace.width)
        {
            col = 0;
            ++row;
            x = workspace.x;
        }
        int y = workspace.y + workspace.height - (row + 1) * (titleBarHeight + gap);
        win->setRelativeRect(IntRect(x, y, iconWidth, titleBarHeight));
        ++col;
    }
}

void Environment::maximizeAllWindows()
{
    if (!mRoot)
        return;
    IntRect workspace = getWorkspaceRect();
    for (Element* child : mRoot->getChildren())
    {
        if (child->getType() == ElementType::Window && child->isVisible())
        {
            Window* win = static_cast<Window*>(child);
            win->setMinimized(false);
            win->setRelativeRect(workspace);
        }
    }
}

SidePanel* Environment::addSidePanel(DockSide side, int expandedWidth,
                                     Element* parent, int id, const std::string& title,
                                     SidePanelMode mode)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    SidePanel* panel = new SidePanel(this, p, id, side, expandedWidth, title, mode);
    refreshDockedPanelInsets(); // an existing BottomPanel needs to narrow itself for this new SidePanel
    return panel;
}

BottomPanel* Environment::addBottomPanel(int expandedHeight, Element* parent, int id, const std::string& title)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    return new BottomPanel(this, p, id, expandedHeight, title);
}

EditorWorkspace* Environment::addEditorWorkspace(Element* parent, int id)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    IntRect rect = (p == mRoot)
        ? getWorkspaceRect()
        : IntRect(0, 0, p->getRelativeRect().width, p->getRelativeRect().height);
    EditorWorkspace* workspace = new EditorWorkspace(this, p, id, rect);
    if (p != mRoot)
        workspace->setAnchors(true, true, true, true);
    return workspace;
}

MessageBox* Environment::addMessageBox(const std::string& caption, const std::string& message,
                                       MessageBoxButtons buttons, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    return new MessageBox(this, p, id, caption, message, buttons);
}

Timeline* Environment::addTimeline(const IntRect& rect, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    return new Timeline(this, p, id, rect);
}

Timer* Environment::addTimer(const IntRect& rect, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    return new Timer(this, p, id, rect);
}

CircularDial* Environment::addCircularDial(const IntRect& rect, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    return new CircularDial(this, p, id, rect);
}

StatusBar* Environment::addStatusBar(int height, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    StatusBar* bar = new StatusBar(this, p, id, height);
    refreshDockedPanelInsets();
    return bar;
}

Panel* Environment::addPanel(const IntRect& rect, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;
    Element* p = parent ? parent : mRoot;
    return new Panel(this, p, id, rect);
}

} // namespace UI
} // namespace Aurora
