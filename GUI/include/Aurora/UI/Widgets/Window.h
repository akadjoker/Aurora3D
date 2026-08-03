#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

class Button;

class Window : public Element
{
public:
    Window(Environment* env, Element* parent, int id, const IntRect& rect);
    virtual ~Window();

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    // Repositions the close/minimize buttons and calls onResized() -
    // overridden (not just handled inside updateResize()'s own drag-resize
    // path) so any resize, including Environment::setScreenSize() clamping
    // the window back into a shrunk screen, keeps them and any subclass's
    // own child layout (see FileOpenDialog::onResized()) in sync.
    virtual void setRelativeRect(const IntRect& rect) override;

    // A modal window dims and swallows input to everything behind it via a
    // full-screen catch-all overlay element inserted as a sibling right
    // below this window in z-order (see ModalOverlay in Window.cpp) -
    // bringing this window and its overlay to the front of the shared
    // parent. That's the whole mechanism: no changes to Environment's
    // mouse/focus dispatch, which already picks the top-most element at a
    // point (see Environment::getElementAt()) - the overlay just physically
    // covers the rest of the screen.
    void setModal(bool modal);
    bool isModal() const { return mModal; }

    void setDrawBackground(bool draw) { mDrawBackground = draw; }
    bool isDrawingBackground() const { return mDrawBackground; }

    void setShowMinimizeButton(bool show);

    void close();

 
    void setMinimized(bool minimized);
    bool isMinimized() const { return mMinimized; }

    int getTitleBarHeight() const;
    IntRect getClientArea() const;

    void setResizable(bool resizable) { mResizable = resizable; }
    bool isResizable() const { return mResizable; }

    // The size this window was created at, or last drag-resized to by the
    // user - NOT necessarily its current size. Environment::setScreenSize()
    // shrinks (and clamps the position of) windows that no longer fit a
    // smaller screen, but sizes them relative to *this*, not their current
    // (possibly already-shrunk) size - otherwise a window shrunk to fit a
    // small screen would stay stuck small forever even after the screen
    // grows back (e.g. un-maximizing then re-maximizing).
    int getPreferredWidth() const { return mPreferredWidth; }
    int getPreferredHeight() const { return mPreferredHeight; }

    static const int CloseButtonId = -100;
    static const int MinimizeButtonId = -101;
    static const int ResizeGripSize = 14;

protected:
    // Called after anything changes the window's width/height (not on the
    // initial construction size) - a user drag-resize or a programmatic
    // setRelativeRect() call alike. Subclasses with a fixed child layout
    // (built once in their constructor from the window's initial rect)
    // override this to reposition/resize their children to the new client
    // area.
    virtual void onResized() {}

private:
    bool isInsideTitleBar(int x, int y) const;
    bool isInsideResizeGrip(int x, int y) const;
    void startDrag(int x, int y);
    void updateDrag(int x, int y);
    void stopDrag();
    void startResize(int x, int y);
    void updateResize(int x, int y);
    void stopResize();
    void repositionTitleBarButtons();

    Button* mCloseButton;
    Button* mMinimizeButton;
    bool mDragging;
    int mDragStartX;
    int mDragStartY;
    bool mModal;
    bool mDrawBackground;
    bool mHovered;
    bool mMinimized;
    // Full pre-minimize rect, not just height - Environment::minimizeAllWindows()
    // repositions minimized windows into a cascade (see there), so restoring
    // must bring back the original x/y/width too, not just the height.
    IntRect mRestoreRect;

    bool mResizable;
    bool mResizing;
    int mResizeStartW;
    int mResizeStartH;
    int mResizeStartMouseX;
    int mResizeStartMouseY;

    int mPreferredWidth;
    int mPreferredHeight;

    Element* mModalOverlay;
};

} // namespace UI
} // namespace Aurora
