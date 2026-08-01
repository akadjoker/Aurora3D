#include "Aurora/UI/Widgets/Window.h"
#include "Aurora/UI/Widgets/Button.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
    namespace UI
    {

        Window::Window(Environment *env, Element *parent, int id, const IntRect &rect)
            : Element(env, parent, id, rect), mCloseButton(nullptr), mDragging(false), mDragStartX(0), mDragStartY(0), mModal(false), mDrawBackground(true), mHovered(false)
        {
            // Close button in the top-right corner of the title bar.
            const int titleBarHeight = getTitleBarHeight();
            const int btnSize = titleBarHeight - 4;
            IntRect closeRect(rect.width - btnSize - 4, 2, btnSize, btnSize);
            mCloseButton = mEnvironment->addButton(closeRect, this, CloseButtonId, "X");
            if (mCloseButton)
                mCloseButton->setSubElement(true);

            updateAbsolutePosition();
        }

        Window::~Window()
        {
            // The close button is a child element and will be deleted by ~Element().
        }

        int Window::getTitleBarHeight() const
        {
            Skin *skin = mEnvironment->getSkin();
            if (!skin)
                return 20;
            return skin->getSize(DefaultSize::WindowButtonWidth) + 4;
        }

        IntRect Window::getClientArea() const
        {
            const int titleBarHeight = getTitleBarHeight();
            IntRect client;
            client.x = 1;
            client.y = titleBarHeight;
            client.width = mRelativeRect.width - 2;
            client.height = mRelativeRect.height - titleBarHeight - 1;
            return client;
        }

        bool Window::isInsideTitleBar(int x, int y) const
        {
            if (!isPointInside(x, y))
                return false;

            int localY = y - rectTop(mAbsoluteRect);
            return localY < getTitleBarHeight();
        }

        void Window::startDrag(int x, int y)
        {
            if (!mDragging)
            {
                mDragging = true;
                mDragStartX = x;
                mDragStartY = y;
                bringToFront(this);
            }
        }

        void Window::updateDrag(int x, int y)
        {
            if (!mDragging)
                return;

            int dx = x - mDragStartX;
            int dy = y - mDragStartY;

            IntRect newRect = mRelativeRect;
            newRect.x += dx;
            newRect.y += dy;
            setRelativeRect(newRect);

            mDragStartX = x;
            mDragStartY = y;
        }

        void Window::stopDrag()
        {
            mDragging = false;
        }

        void Window::close()
        {
            Event evt;
            evt.type = EventType::WindowClosed;
            evt.caller = this;
            evt.mouseX = 0;
            evt.mouseY = 0;

            if (mParent)
                mParent->onEvent(evt);

            setVisible(false);
        }

        bool Window::onEvent(const Event &event)
        {
            switch (event.type)
            {
            case EventType::ElementHovered:
                mHovered = true;
                return true;

            case EventType::ElementLeft:
                mHovered = false;
                return true;

            case EventType::MousePressed:
                if (isInsideTitleBar(event.mouseX, event.mouseY) &&
                    event.mouseButton == 0)
                {
                    bringToFront(this);
                    startDrag(event.mouseX, event.mouseY);
                    return true;
                }
                return true;

            case EventType::MouseMoved:
                updateDrag(event.mouseX, event.mouseY);
                return true;

            case EventType::MouseReleased:
                if (event.mouseButton == 0)
                    stopDrag();
                return true;

            case EventType::ButtonClicked:
                if (event.caller == mCloseButton)
                {
                    close();
                    return true;
                }
                break;

            default:
                break;
            }

            return Element::onEvent(event);
        }

        void Window::draw()
        {
            if (!mVisible)
                return;

            Skin *skin = mEnvironment->getSkin();
            BatchRenderer *batch = mEnvironment->getBatchRenderer();
            if (!skin || !batch)
                return;

            const int titleBarHeight = getTitleBarHeight();

            // Title bar rectangle.
            IntRect titleBarRect;
            titleBarRect.x = rectLeft(mAbsoluteRect);
            titleBarRect.y = rectTop(mAbsoluteRect);
            titleBarRect.width = mAbsoluteRect.width;
            titleBarRect.height = titleBarHeight;

            // Window background / client area.
            IntRect clientRect = mAbsoluteRect;
            clientRect.y += titleBarHeight;
            clientRect.height -= titleBarHeight;

            // Draw the full window frame, client background and title bar in one call.
            skin->drawWindowBackground(skin->getColor(DefaultColor::ActiveCaption),
                                       true, mAbsoluteRect, &mAbsoluteClippingRect,
                                       nullptr);

            // Draw title text.
            if (!mText.empty())
            {
                Color titleColor = skin->getColor(DefaultColor::ActiveCaption) == Color(0, 0, 128, 255)
                                       ? Color(255, 255, 255, 255)
                                       : skin->getColor(DefaultColor::ButtonText);
                Font *font = skin->getFont();
                const int fontSize = 16;
                int textY = rectTop(titleBarRect) +
                            (titleBarHeight - font->getLineHeight(fontSize)) / 2;
                int textX = rectLeft(titleBarRect) + 4;
                font->drawText(batch, mText, textX, textY, fontSize, titleColor);
            }

            // Draw children (close button, etc.)
            Element::draw();
        }

    } // namespace UI
} // namespace Aurora
