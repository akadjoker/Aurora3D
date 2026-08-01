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

    int getTitleBarHeight() const;
    IntRect getClientArea() const;

    static const int CloseButtonId = -100;

private:
    bool isInsideTitleBar(int x, int y) const;
    void startDrag(int x, int y);
    void updateDrag(int x, int y);
    void stopDrag();

    Button* mCloseButton;
    bool mDragging;
    int mDragStartX;
    int mDragStartY;
    bool mModal;
    bool mDrawBackground;
    bool mHovered;
};

} // namespace UI
} // namespace Aurora
