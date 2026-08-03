#include "Aurora/UI/Widgets/Window.h"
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
        // Full-screen catch-all sibling inserted right below a modal Window
        // in z-order (see Window::setModal()). Dims the rest of the screen
        // and swallows mouse events that reach it - which, since
        // Environment::getElementAt() always hit-tests top-most-first, is
        // exactly everything not covered by the modal window itself.
        class ModalOverlay : public Element
        {
        public:
            ModalOverlay(Environment* env, Element* parent, const IntRect& rect)
                : Element(env, parent, -1, rect)
            {
                setSubElement(true);
                setAnchors(true, true, true, true); // stretch with the parent (e.g. screen resize)
            }

            virtual void draw() override
            {
                if (!mVisible)
                    return;
                Skin* skin = mEnvironment->getSkin();
                BatchRenderer* batch = mEnvironment->getBatchRenderer();
                if (!skin || !batch)
                    return;
                applyClip(batch);
                skin->draw2DRectangle(Color(0, 0, 0, 120), mAbsoluteRect, &mAbsoluteClippingRect);
            }

            virtual bool onEvent(const Event& event) override
            {
                switch (event.type)
                {
                case EventType::MousePressed:
                case EventType::MouseReleased:
                case EventType::MouseWheel:
                    return true; // swallow - never bubbles to whatever's dimmed behind it
                default:
                    return false;
                }
            }
        };
        }

        Window::Window(Environment *env, Element *parent, int id, const IntRect &rect)
            : Element(env, parent, id, rect), mCloseButton(nullptr), mMinimizeButton(nullptr), mDragging(false), mDragStartX(0), mDragStartY(0), mModal(false), mDrawBackground(true), mHovered(false), mMinimized(false), mRestoreRect(rect), mResizable(true), mResizing(false), mResizeStartW(0), mResizeStartH(0), mResizeStartMouseX(0), mResizeStartMouseY(0), mPreferredWidth(rect.width), mPreferredHeight(rect.height), mModalOverlay(nullptr)
        {
            setType(ElementType::Window);

            // Close button in the top-right corner of the title bar.
            const int titleBarHeight = getTitleBarHeight();
            const int btnSize = titleBarHeight - 4;
            IntRect closeRect(rect.width - btnSize - 4, 2, btnSize, btnSize);
            mCloseButton = mEnvironment->addButton(closeRect, this, CloseButtonId, "X");
            if (mCloseButton)
                mCloseButton->setSubElement(true);

            // Minimize button just to the left of the close button.
            IntRect minimizeRect(rect.width - (btnSize + 4) * 2, 2, btnSize, btnSize);
            mMinimizeButton = mEnvironment->addButton(minimizeRect, this, MinimizeButtonId, "_");
            if (mMinimizeButton)
                mMinimizeButton->setSubElement(true);

            updateAbsolutePosition();
        }

        void Window::setRelativeRect(const IntRect& rect)
        {
            Element::setRelativeRect(rect);
            repositionTitleBarButtons();
            onResized();
        }

        void Window::repositionTitleBarButtons()
        {
            const int titleBarHeight = getTitleBarHeight();
            const int btnSize = titleBarHeight - 4;
            const int w = mRelativeRect.width;

            if (mCloseButton)
                mCloseButton->setRelativeRect(IntRect(w - btnSize - 4, 2, btnSize, btnSize));
            if (mMinimizeButton)
                mMinimizeButton->setRelativeRect(IntRect(w - (btnSize + 4) * 2, 2, btnSize, btnSize));
        }

        Window::~Window()
        {
            // The close button is a child element and will be deleted by ~Element().
            // The overlay is a sibling (child of mParent, not of this window), so it
            // needs its own explicit cleanup here.
            delete mModalOverlay;
        }

        void Window::setModal(bool modal)
        {
            if (mModal == modal)
                return;
            mModal = modal;

            if (mModal)
            {
                if (!mModalOverlay && mParent)
                {
                    IntRect parentRect = mParent->getRelativeRect();
                    mModalOverlay = new ModalOverlay(mEnvironment, mParent, IntRect(0, 0, parentRect.width, parentRect.height));
                    mParent->bringToFront(mModalOverlay);
                    mParent->bringToFront(this); // keep this window above its own overlay
                }
            }
            else if (mModalOverlay)
            {
                delete mModalOverlay;
                mModalOverlay = nullptr;
            }
        }

        void Window::setShowMinimizeButton(bool show)
        {
            if (mMinimizeButton)
                mMinimizeButton->setVisible(show);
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

        bool Window::isInsideResizeGrip(int x, int y) const
        {
            if (!mResizable || mMinimized)
                return false;
            int gx = rectRight(mAbsoluteRect) - ResizeGripSize;
            int gy = rectBottom(mAbsoluteRect) - ResizeGripSize;
            return x >= gx && x < rectRight(mAbsoluteRect) && y >= gy && y < rectBottom(mAbsoluteRect);
        }

        void Window::startResize(int x, int y)
        {
            if (!mResizing)
            {
                mResizing = true;
                mResizeStartMouseX = x;
                mResizeStartMouseY = y;
                mResizeStartW = mRelativeRect.width;
                mResizeStartH = mRelativeRect.height;
            }
        }

        void Window::updateResize(int x, int y)
        {
            if (!mResizing)
                return;

            int dx = x - mResizeStartMouseX;
            int dy = y - mResizeStartMouseY;

            const int minW = 120;
            const int minH = getTitleBarHeight() + 60;

            IntRect r = mRelativeRect;
            r.width = Max(minW, mResizeStartW + dx);
            r.height = Max(minH, mResizeStartH + dy);
            setRelativeRect(r); // now also reposition-buttons + onResized(), see the override above
            mRestoreRect = r;

            // This is an intentional, user-driven resize - it redefines what
            // "preferred" means going forward (unlike Environment::setScreenSize()
            // auto-shrinking the window to fit a smaller screen, which must
            // NOT touch this, or the window could never grow back).
            mPreferredWidth = r.width;
            mPreferredHeight = r.height;
        }

        void Window::stopResize()
        {
            mResizing = false;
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
            if (mModalOverlay)
                mModalOverlay->setVisible(false);
        }

        void Window::setMinimized(bool minimized)
        {
            if (mMinimized == minimized)
                return;
            mMinimized = minimized;

            IntRect r = mRelativeRect;
            if (mMinimized)
            {
                mRestoreRect = mRelativeRect;
                r.height = getTitleBarHeight();
            }
            else
            {
                r = mRestoreRect;
            }
            setRelativeRect(r);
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
                if (isInsideResizeGrip(event.mouseX, event.mouseY) && event.mouseButton == 0)
                {
                    bringToFront(this);
                    startResize(event.mouseX, event.mouseY);
                    return true;
                }
                if (isInsideTitleBar(event.mouseX, event.mouseY) &&
                    event.mouseButton == 0)
                {
                    bringToFront(this);
                    startDrag(event.mouseX, event.mouseY);
                    return true;
                }
                return true;

            case EventType::MouseMoved:
                if (mResizing)
                    updateResize(event.mouseX, event.mouseY);
                else
                    updateDrag(event.mouseX, event.mouseY);
                return true;

            case EventType::MouseReleased:
                if (event.mouseButton == 0)
                {
                    stopDrag();
                    stopResize();
                }
                return true;

            case EventType::ButtonClicked:
                if (event.caller == mCloseButton)
                {
                    close();
                    return true;
                }
                if (event.caller == mMinimizeButton)
                {
                    setMinimized(!mMinimized);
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
            applyClip(batch);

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
                Color titleColor = skin->getColor(DefaultColor::ActiveCaptionText);
                Font *font = skin->getFont();
                const int fontSize = 12;
                int textY = rectTop(titleBarRect) +
                            (titleBarHeight - font->getLineHeight(fontSize)) / 2;
                int textX = rectLeft(titleBarRect) + 4;
                font->drawText(batch, mText, textX, textY, fontSize, titleColor);
            }

            if (mResizable && !mMinimized)
            {
                Color gripColor = skin->getColor(DefaultColor::Shadow);
                batch->SetColor(gripColor.r, gripColor.g, gripColor.b, gripColor.a);
                int gx = rectRight(mAbsoluteRect) - 3;
                int gy = rectBottom(mAbsoluteRect) - 3;
                for (int i = 1; i <= 3; ++i)
                {
                    int off = i * 4;
                    batch->DrawLine(static_cast<float>(gx - off), static_cast<float>(gy),
                                    static_cast<float>(gx), static_cast<float>(gy - off));
                }
            }

            // Draw children (close button, etc.)
            Element::draw();
        }

    } // namespace UI
} // namespace Aurora
