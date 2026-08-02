#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Widgets/Button.h"
#include "Aurora/UI/Widgets/StaticText.h"
#include "Aurora/UI/Widgets/CheckBox.h"
#include "Aurora/UI/Widgets/Window.h"
#include "Aurora/UI/Widgets/ScrollBar.h"
#include "Aurora/UI/Widgets/ListBox.h"
#include "Aurora/UI/Widgets/ComboBox.h"
#include "Aurora/UI/Widgets/TabControl.h"
#include "Aurora/UI/Widgets/EditBox.h"
#include "Aurora/UI/Widgets/FileOpenDialog.h"
#include "Aurora/UI/Widgets/FileListView.h"
#include "Aurora/UI/Widgets/Image.h"
#include "Aurora/UI/Widgets/Toolbar.h"
#include "Aurora/UI/Widgets/ContextMenu.h"
#include "Aurora/UI/Widgets/Menu.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

Environment::Environment(BatchRenderer* batch, int screenWidth, int screenHeight)
    : mBatch(batch)
    , mFocus(nullptr)
    , mHovered(nullptr)
    , mEventReceiver(nullptr)
    , mClipboard(nullptr)
    , mScreenWidth(screenWidth)
    , mScreenHeight(screenHeight)
    , mLastMouseX(-1)
    , mLastMouseY(-1)
    , mLeftMouseDown(false)
{
}

Environment::~Environment()
{
    shutdown();
}

bool Environment::init()
{
    if (!mBatch)
        return false;

    mSkin.reset(new Skin(SkinType::Classic, mBatch));
    mRoot.reset(new Element(this, nullptr, -1, IntRect(0, 0, mScreenWidth, mScreenHeight)));
    return true;
}

void Environment::shutdown()
{
    mRoot.reset();
    mSkin.reset();
    mFocus = nullptr;
    mHovered = nullptr;
}

void Environment::setScreenSize(int width, int height)
{
    mScreenWidth = width;
    mScreenHeight = height;
    if (mRoot)
    {
        mRoot->setRelativeRect(IntRect(0, 0, width, height));
        mRoot->updateAbsolutePosition();
    }
}

void Environment::update(float dt)
{
    (void)dt;
    // Reserved for animations, tooltip timers, etc.
}

void Environment::drawAll()
{
    if (mRoot)
        mRoot->draw();

    // Every widget sets its own clip rect before drawing; clear it after the
    // whole tree so it doesn't leak into whatever's drawn next (3D scene,
    // another HUD pass, ...).
    if (mBatch)
        mBatch->ClearClipRect();
}

void Environment::onMouseMove(int x, int y)
{
    if (!mRoot)
        return;

    Element* hovered = getElementAt(x, y, mRoot.get());
    Element* logicalHovered = getLogicalHovered(hovered);
    if (logicalHovered != mHovered)
    {
        if (mHovered)
            sendHoverLeave(mHovered);
        if (logicalHovered)
            sendHoverEnter(logicalHovered);
        mHovered = logicalHovered;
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

    Element* hovered = getElementAt(x, y, mRoot.get());
    if (hovered)
        setFocus(hovered);
    else
        setFocus(nullptr);

    Event pressEvent;
    pressEvent.type = EventType::MousePressed;
    pressEvent.mouseX = x;
    pressEvent.mouseY = y;
    pressEvent.mouseButton = button;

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

    Element* hovered = getElementAt(x, y, mRoot.get());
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

    Element* hovered = getElementAt(x, y, mRoot.get());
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

Element* Environment::getElementAt(int x, int y, Element* root)
{
    if (!root || !root->isVisible() || !root->isEnabled())
        return nullptr;

    // Traverse children in reverse (top-most first)
    const std::vector<Element*>& children = root->getChildren();
    for (auto it = children.rbegin(); it != children.rend(); ++it)
    {
        Element* found = getElementAt(x, y, *it);
        if (found)
            return found;
    }

    if (root != mRoot.get() && root->isPointInside(x, y))
        return root;

    return nullptr;
}

bool Environment::setFocus(Element* element)
{
    if (element == mFocus)
        return true;

    Element* oldFocus = mFocus;

    if (mFocus)
    {
        Event evt;
        evt.type = EventType::ElementFocusLost;
        evt.caller = mFocus;
        evt.related = element;
        mFocus->onEvent(evt);
    }

    mFocus = element;

    if (mFocus)
    {
        Event evt;
        evt.type = EventType::ElementFocused;
        evt.caller = mFocus;
        evt.related = oldFocus;
        mFocus->onEvent(evt);
    }

    // Menu bars and open context menus must stay on top of regular widgets
    // (windows, buttons, etc.) even when those widgets gain focus.
    bringMenusToFront();

    return true;
}

void Environment::bringMenusToFront()
{
    if (!mRoot)
        return;

    for (Element* child : mRoot->getChildren())
    {
        if (dynamic_cast<Menu*>(child) || dynamic_cast<ContextMenu*>(child))
            mRoot->bringToFront(child);
    }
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
    if (mEventReceiver)
        return mEventReceiver->onEvent(event);
    return false;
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

    Element* p = parent ? parent : mRoot.get();
    Button* button = new Button(this, p, id, rect);
    button->setText(text);
    return button;
}

StaticText* Environment::addStaticText(const std::string& text, const IntRect& rect,
                                       Element* parent, int id)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot.get();
    StaticText* st = new StaticText(this, p, id, rect);
    st->setText(text);
    return st;
}

CheckBox* Environment::addCheckBox(const IntRect& rect, Element* parent, int id,
                                    const std::string& text)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot.get();
    CheckBox* cb = new CheckBox(this, p, id, rect);
    cb->setText(text);
    return cb;
}

Window* Environment::addWindow(const std::string& text, const IntRect& rect,
                                Element* parent, int id, bool modal)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot.get();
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

    Element* p = parent ? parent : mRoot.get();
    ScrollBar* sb = new ScrollBar(this, p, id, rect, horizontal);
    return sb;
}

ListBox* Environment::addListBox(const IntRect& rect, Element* parent,
                                  int id, bool drawBack)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot.get();
    ListBox* lb = new ListBox(this, p, id, rect, true, drawBack);
    return lb;
}

ComboBox* Environment::addComboBox(const IntRect& rect, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot.get();
    ComboBox* cb = new ComboBox(this, p, id, rect);
    return cb;
}

TabControl* Environment::addTabControl(const IntRect& rect, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot.get();
    TabControl* tc = new TabControl(this, p, id, rect);
    return tc;
}

EditBox* Environment::addEditBox(const IntRect& rect, Element* parent, int id,
                                 const std::string& text, bool border)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot.get();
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

    Element* p = parent ? parent : mRoot.get();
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

    Element* p = parent ? parent : mRoot.get();
    return new FileListView(this, p, id, rect, drawBack);
}

Image* Environment::addImage(const IntRect& rect, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot.get();
    return new Image(this, p, id, rect);
}

Toolbar* Environment::addToolbar(Element* parent, int id)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot.get();
    return new Toolbar(this, p, id);
}

ContextMenu* Environment::addContextMenu(const IntRect& rect, Element* parent, int id)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot.get();
    return new ContextMenu(this, p, id, rect, true, true);
}

Menu* Environment::addMenu(Element* parent, int id)
{
    if (!mRoot)
        return nullptr;

    Element* p = parent ? parent : mRoot.get();
    IntRect rect(0, 0, p->getAbsoluteRect().width, 0);
    return new Menu(this, p, id, rect);
}

} // namespace UI
} // namespace Aurora
