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

    void setModal(bool modal) { mModal = modal; }
    bool isModal() const { return mModal; }

    void setDrawBackground(bool draw) { mDrawBackground = draw; }
    bool isDrawingBackground() const { return mDrawBackground; }

    void close();

 
    void setMinimized(bool minimized);
    bool isMinimized() const { return mMinimized; }

    int getTitleBarHeight() const;
    IntRect getClientArea() const;

    void setResizable(bool resizable) { mResizable = resizable; }
    bool isResizable() const { return mResizable; }

    static const int CloseButtonId = -100;
    static const int MinimizeButtonId = -101;
    static const int ResizeGripSize = 14;

protected:
    // Called after a drag-resize changes width/height (not on the initial
    // construction size). Subclasses with a fixed child layout (built once
    // in their constructor from the window's initial rect) override this to
    // reposition/resize their children to the new client area.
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
    int mRestoreHeight;

    bool mResizable;
    bool mResizing;
    int mResizeStartW;
    int mResizeStartH;
    int mResizeStartMouseX;
    int mResizeStartMouseY;
};

} // namespace UI
} // namespace Aurora
