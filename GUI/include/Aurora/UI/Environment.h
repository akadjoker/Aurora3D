#pragma once

#include "Aurora/UI/Element.h"
#include "Aurora/UI/Event.h"
#include "Aurora/UI/EventReceiver.h"
#include "Aurora/UI/Skin.h"
#include <memory>

namespace Aurora
{
class BatchRenderer;

namespace UI
{

class Button;
class StaticText;
class CheckBox;
class Window;
class ScrollBar;
class ListBox;
class ComboBox;

class Environment
{
public:
    Environment(BatchRenderer* batch, int screenWidth, int screenHeight);
    ~Environment();

    bool init();
    void shutdown();

    // Called once per frame; currently reserved for animations / tooltip timers.
    void update(float dt);
    void drawAll();

    // Input feed (called by the application from its own input backend).
    void onMouseMove(int x, int y);
    void onMousePressed(int x, int y, int button);
    void onMouseReleased(int x, int y, int button);
    void onMouseWheel(int x, int y, int delta);
    void onKeyPressed(int keyCode);
    void onKeyReleased(int keyCode);
    void onCharacter(int character);

    void setScreenSize(int width, int height);

    void setEventReceiver(EventReceiver* receiver) { mEventReceiver = receiver; }
    EventReceiver* getEventReceiver() const { return mEventReceiver; }

    Skin* getSkin() const { return mSkin.get(); }
    BatchRenderer* getBatchRenderer() const { return mBatch; }
    Element* getRoot() const { return mRoot.get(); }

    Element* getFocus() const { return mFocus; }
    bool setFocus(Element* element);
    bool removeFocus(Element* element);
    bool hasFocus(Element* element) const { return mFocus == element; }

    Element* getHovered() const { return mHovered; }

    // Forward a GUI event that reached the root to the user event receiver.
    bool onGuiEvent(const Event& event);

    // Factory methods
    Button* addButton(const IntRect& rect, Element* parent = nullptr, int id = -1,
                       const std::string& text = "");
    StaticText* addStaticText(const std::string& text, const IntRect& rect,
                              Element* parent = nullptr, int id = -1);
    CheckBox* addCheckBox(const IntRect& rect, Element* parent = nullptr, int id = -1,
                           const std::string& text = "");
    class Window* addWindow(const std::string& text, const IntRect& rect,
                             Element* parent = nullptr, int id = -1,
                             bool modal = false);
    class ScrollBar* addScrollBar(const IntRect& rect, bool horizontal,
                                   Element* parent = nullptr, int id = -1);
    class ListBox* addListBox(const IntRect& rect, Element* parent = nullptr,
                               int id = -1, bool drawBack = true);
    class ComboBox* addComboBox(const IntRect& rect, Element* parent = nullptr, int id = -1);

private:
    Element* getElementAt(int x, int y, Element* root);
    Element* getLogicalHovered(Element* element) const;
    void sendHoverLeave(Element* element);
    void sendHoverEnter(Element* element);

    BatchRenderer* mBatch;
    std::unique_ptr<Element> mRoot;
    std::unique_ptr<Skin> mSkin;

    Element* mFocus;
    Element* mHovered;
    EventReceiver* mEventReceiver;

    int mScreenWidth;
    int mScreenHeight;

    int mLastMouseX;
    int mLastMouseY;
    bool mLeftMouseDown;
};

} // namespace UI
} // namespace Aurora
