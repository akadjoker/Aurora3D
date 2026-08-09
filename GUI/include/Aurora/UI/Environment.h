#pragma once

#include "Aurora/UI/Element.h"
#include "Aurora/UI/Event.h"
#include "Aurora/UI/EventReceiver.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/UI/ClipboardProvider.h"
#include <vector>

namespace Aurora
{
class BatchRenderer;

namespace UI
{

class Button;
class StaticText;
class CheckBox;
class RadioButton;
class GroupBox;
class Window;
class ScrollBar;
class Slider;
class ProgressBar;
class Switch;
class DragFloat;
class VectorField;
class ColorField;
class PropertyGrid;
class ListBox;
class ComboBox;
class TreeView;
class TabControl;
class EditBox;
class FileOpenDialog;
class FileListView;
class Image;
class Toolbar;
class ContextMenu;
class Menu;
class Toast;
enum class ToastSeverity;
class SidePanel;
enum class DockSide;
enum class SidePanelMode;
class MessageBox;
enum class MessageBoxButtons : unsigned int;
class Timeline;
class StatusBar;
class Panel;
class BottomPanel;
class EditorWorkspace;

class Environment
{
public:
    Environment(BatchRenderer* batch, int screenWidth, int screenHeight);
    ~Environment();

    bool init(SkinType skinType = SkinType::Classic);
    void shutdown();

    // Called once per frame; currently reserved for animations / tooltip timers.
    void update(float dt);
    void drawAll();

    // Polls Aurora::Platform::Input directly (mouse move/press/release/wheel,
    // character input, key press with repeat) and feeds it through
    // onMouseMove()/onMousePressed()/etc below. Call once per frame, after
    // Aurora::Platform::Device::update(), instead of copy-pasting the
    // mouse/keyboard glue into every GUI-using demo.
    void processEvents(float dt);

    // Input feed (called by the application from its own input backend).
    void onMouseMove(int x, int y);
    void onMousePressed(int x, int y, int button);
    void onMouseReleased(int x, int y, int button);
    void onMouseWheel(int x, int y, int delta);
    void onKeyPressed(int keyCode, bool ctrl = false);
    void onKeyReleased(int keyCode);
    void onCharacter(int character);

    void setScreenSize(int width, int height);

    void setEventReceiver(EventReceiver* receiver) { mEventReceiver = receiver; }
    EventReceiver* getEventReceiver() const { return mEventReceiver; }

    Skin* getSkin() const { return mSkin; }
    BatchRenderer* getBatchRenderer() const { return mBatch; }
    Element* getRoot() const { return mRoot; }

    // Android findViewById-style lookup: searches the element tree for the
    // first element (any depth) with the given id, or null if none matches.
    // Lets callers (and, later, script bindings) fetch a widget by the id
    // it was created with instead of keeping a C++ pointer to it around.
    Element* getElementById(int id) const;

    Element* getFocus() const { return mFocus; }
    bool setFocus(Element* element);
    bool removeFocus(Element* element);
    bool hasFocus(Element* element) const { return mFocus == element; }

    Element* getHovered() const { return mHovered; }

    void setClipboardProvider(ClipboardProvider* provider) { mClipboard = provider; }
    ClipboardProvider* getClipboardProvider() const { return mClipboard; }

    // Forward a GUI event that reached the root to the user event receiver
    // and to any callback registered via on() for the event's caller id.
    bool onGuiEvent(const Event& event);

    // Id-keyed event callback, e.g. for a scripting bridge to hook a widget
    // by id (see getElementById()) instead of holding a C++ pointer to it.
    // Plain function pointer + userdata on purpose - no std::function, so a
    // script binding's trampoline + closure ref fits directly in userdata
    // with no extra heap allocation per callback.
    using EventCallback = void (*)(const Event& event, void* userdata);
    void on(int id, EventType type, EventCallback callback, void* userdata = nullptr);

    // Factory methods
    Button* addButton(const IntRect& rect, Element* parent = nullptr, int id = -1,
                       const std::string& text = "");
    StaticText* addStaticText(const std::string& text, const IntRect& rect,
                              Element* parent = nullptr, int id = -1);
    CheckBox* addCheckBox(const IntRect& rect, Element* parent = nullptr, int id = -1,
                           const std::string& text = "");
    RadioButton* addRadioButton(const IntRect& rect, Element* parent = nullptr, int id = -1,
                                const std::string& text = "");
    GroupBox* addGroupBox(const IntRect& rect, Element* parent = nullptr, int id = -1,
                          const std::string& title = "");
    class Window* addWindow(const std::string& text, const IntRect& rect,
                             Element* parent = nullptr, int id = -1,
                             bool modal = false);
    class ScrollBar* addScrollBar(const IntRect& rect, bool horizontal,
                                   Element* parent = nullptr, int id = -1);
    class Slider* addSlider(const IntRect& rect, bool horizontal = true,
                            Element* parent = nullptr, int id = -1);
    class ProgressBar* addProgressBar(const IntRect& rect, bool horizontal = true,
                                      Element* parent = nullptr, int id = -1);
    class Switch* addSwitch(const IntRect& rect, Element* parent = nullptr, int id = -1);
    class DragFloat* addDragFloat(const IntRect& rect, Element* parent = nullptr, int id = -1);
    class PropertyGrid* addPropertyGrid(const IntRect& rect, Element* parent = nullptr, int id = -1);
    class VectorField* addVectorField(const IntRect& rect, int componentCount,
                                      Element* parent = nullptr, int id = -1);
    class ColorField* addColorField(const IntRect& rect, bool useAlpha = true,
                                    Element* parent = nullptr, int id = -1);
    class ListBox* addListBox(const IntRect& rect, Element* parent = nullptr,
                               int id = -1, bool drawBack = true);
    class TreeView* addTreeView(const IntRect& rect, Element* parent = nullptr,
                                int id = -1, bool drawBack = true);
    class ComboBox* addComboBox(const IntRect& rect, Element* parent = nullptr, int id = -1);
    class TabControl* addTabControl(const IntRect& rect, Element* parent = nullptr, int id = -1);
    class EditBox* addEditBox(const IntRect& rect, Element* parent = nullptr, int id = -1,
                              const std::string& text = "", bool border = true);
    class FileOpenDialog* addFileOpenDialog(const std::string& title, Element* parent = nullptr,
                                            int id = -1, const std::string& startDir = "");
    class FileOpenDialog* addSelectFolderDialog(const std::string& title, Element* parent = nullptr,
                                                int id = -1, const std::string& startDir = "");
    class FileOpenDialog* addImageOpenDialog(const std::string& title, Element* parent = nullptr,
                                             int id = -1, const std::string& startDir = "");
    class FileListView* addFileListView(const IntRect& rect, Element* parent = nullptr,
                                        int id = -1, bool drawBack = true);
    class Image* addImage(const IntRect& rect, Element* parent = nullptr, int id = -1);
    class Toolbar* addToolbar(Element* parent = nullptr, int id = -1);

    ContextMenu* addContextMenu(const IntRect& rect, Element* parent = nullptr, int id = -1);
    Menu* addMenu(Element* parent = nullptr, int id = -1);

    // Qt/Windows-style batch window commands (e.g. for a "Window" menu),
    // operating on every visible top-level Window. All three work within
    // the workspace rect - the screen area left over once Menu/Toolbar/
    // StatusBar/SidePanel chrome is excluded (see getWorkspaceRect()) - so
    // tiled/maximized windows don't end up underneath any of that.
    //
    // tileWindows(): arranges every non-minimized window into a
    // non-overlapping grid; minimized windows are left as they are.
    // minimizeAllWindows(): minimizes every window.
    // maximizeAllWindows(): un-minimizes and resizes every window to fill
    // the workspace rect exactly (so, like a real MDI "maximize", they end
    // up fully overlapping each other - it's a per-window transform, not a
    // layout, same as clicking each one's own maximize would do).
    void tileWindows();
    void minimizeAllWindows();
    void maximizeAllWindows();

    // The screen area not covered by any visible Menu/Toolbar (top),
    // StatusBar (bottom), or SidePanel (left/right) - what's left for
    // regular Windows/content to live in.
    IntRect getWorkspaceRect() const;

    // Shows a small self-dismissing notification, stacked with any other
    // currently-active toasts in the bottom-right corner (newest at the
    // bottom). Environment owns its lifetime - ticked down and removed
    // automatically each update(dt), nothing else to call.
    void showToast(const std::string& text, ToastSeverity severity, float duration = 3.0f);
    int getActiveToastCount() const { return static_cast<int>(mToasts.size()); }

    class SidePanel* addSidePanel(DockSide side, int expandedWidth,
                                  Element* parent = nullptr, int id = -1, const std::string& title = "",
                                  SidePanelMode mode = static_cast<SidePanelMode>(0));

    // Sized/centered automatically from the message text and button count -
    // see MessageBox::relayout(). Modal by construction; listen for
    // EventType::DialogResult (or poll getResult()) to see which button
    // closed it.
    class MessageBox* addMessageBox(const std::string& caption, const std::string& message,
                                    MessageBoxButtons buttons, Element* parent = nullptr, int id = -1);

    class Timeline* addTimeline(const IntRect& rect, Element* parent = nullptr, int id = -1);
    class Timer* addTimer(const IntRect& rect, Element* parent = nullptr, int id = -1);
    class CircularDial* addCircularDial(const IntRect& rect, Element* parent = nullptr, int id = -1);

    class StatusBar* addStatusBar(int height = 24, Element* parent = nullptr, int id = -1);

    class Panel* addPanel(const IntRect& rect, Element* parent = nullptr, int id = -1);

    class BottomPanel* addBottomPanel(int expandedHeight, Element* parent = nullptr, int id = -1,
                                      const std::string& title = "");

    // Fixed editor layout with left/centre/right/bottom slots. Unlike a
    // drag-docking system it has one deterministic layout authority: the
    // EditorWorkspace itself. When a side/bottom panel collapses, the
    // centre panel automatically reclaims the released space.
    class EditorWorkspace* addEditorWorkspace(Element* parent = nullptr, int id = -1);

    // Called after adding/changing a Menu/Toolbar/StatusBar/SidePanel -
    // SidePanel and BottomPanel each compute their own extent from
    // whatever chrome/dock-panels are around at the time (see their
    // respective refreshInsets()), so anything added or toggled afterward
    // (in whichever order the caller happens to build its UI) needs to
    // retroactively nudge whatever already existed. SidePanels are
    // refreshed first since BottomPanel's own refreshInsets() depends on
    // their current width. Public since SidePanel/BottomPanel themselves
    // call it (not just Environment's own factories).
    void refreshDockedPanelInsets();

private:
    friend class Element;

    Element* getElementAt(int x, int y, Element* root);
    bool containsElement(const Element* element) const;
    void onElementDestroyed(Element* element);
    Element* getLogicalHovered(Element* element) const;
    void sendHoverLeave(Element* element);
    void sendHoverEnter(Element* element);
    void bringChromeToFront();

    // Runs id-registered on() callbacks matching event.caller's id/type.
    // Called directly from onMousePressed() (not just onGuiEvent()) so a
    // callback registered for MousePressed still fires even on widgets
    // (Window, ListBox, ...) that consume the press themselves for their
    // own drag/select handling and never bubble it up - e.g. a right-click
    // handler that opens a context menu on a widget which already swallows
    // left-click presses.
    bool dispatchCallbacks(const Event& event);

    void relayoutToasts();

    // Draws mHovered's getHintAt() text near the cursor, once it's been
    // hovered continuously for kTooltipDelayMs - called at the end of
    // drawAll() so it paints over everything else.
    void drawTooltip();

    BatchRenderer* mBatch;
    Element* mRoot;
    Skin* mSkin;

    Element* mFocus;
    Element* mHovered;
    double mHoverStartMs;
    EventReceiver* mEventReceiver;
    ClipboardProvider* mClipboard;

    int mScreenWidth;
    int mScreenHeight;

    int mLastMouseX;
    int mLastMouseY;
    bool mLeftMouseDown;

    // Set in onMousePressed() when a dispatched callback changes focus
    // (e.g. right-click opening a context menu). The press that triggered
    // the callback already fully handled that click; skip delivering it -
    // and the paired release - to the thing that just became focused, or a
    // freshly-opened ContextMenu would see this same click's release as a
    // click on one of its own items and close itself immediately.
    Element* mSuppressReleaseFor;

    struct CallbackEntry
    {
        int id;
        EventType type;
        EventCallback callback;
        void* userdata;
    };
    std::vector<CallbackEntry> mCallbacks;

    std::vector<Toast*> mToasts;
};

} // namespace UI
} // namespace Aurora
