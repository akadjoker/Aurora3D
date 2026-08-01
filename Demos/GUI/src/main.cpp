/** ****************************************************************************
  GUIDemo - first test of Aurora::UI:
    * Window + a button and a label
    * Click prints to console
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/Batch.h"
#include "Aurora/GLStateCacheManager.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Widgets/Button.h"
#include "Aurora/UI/Widgets/StaticText.h"
#include "Aurora/UI/Widgets/CheckBox.h"
#include "Aurora/UI/Widgets/Window.h"
#include "Aurora/UI/Widgets/ScrollBar.h"
#include "Aurora/UI/Widgets/ListBox.h"
#include "Aurora/UI/Widgets/ComboBox.h"
#include "Aurora/Platform/Input.h"
#include "Aurora/UI/EventReceiver.h"
#include "SDLPlatformWindow.h"

#include <chrono>
#include <cstdio>

using Clock = std::chrono::steady_clock;

class DemoReceiver : public Aurora::UI::EventReceiver
{
public:
    Aurora::UI::StaticText* label;
    Aurora::UI::StaticText* checkLabel;
    Aurora::UI::StaticText* scrollLabel;
    Aurora::UI::CheckBox* checkBox;
    int clickCount = 0;

    virtual bool onEvent(const Aurora::UI::Event& event) override
    {
        if (event.type == Aurora::UI::EventType::ButtonClicked)
        {
            ++clickCount;
            char buf[64];
            snprintf(buf, sizeof(buf), "Clicks: %d", clickCount);
            if (label)
                label->setText(buf);
            printf("Button clicked! Total: %d\n", clickCount);
            return true;
        }

        if (event.type == Aurora::UI::EventType::CheckBoxChanged)
        {
            bool checked = checkBox ? checkBox->isChecked() : false;
            if (checkLabel)
                checkLabel->setText(checked ? "Checkbox: ON" : "Checkbox: OFF");
            printf("Checkbox changed: %s\n", checked ? "ON" : "OFF");
            return true;
        }

        if (event.type == Aurora::UI::EventType::WindowClosed)
        {
            printf("Window closed (id=%d)\n", event.caller ? event.caller->getId() : -1);
            return true;
        }

        if (event.type == Aurora::UI::EventType::ScrollBarChanged)
        {
            Aurora::UI::ScrollBar* sb = dynamic_cast<Aurora::UI::ScrollBar*>(event.caller);
            if (sb)
            {
                char buf[64];
                snprintf(buf, sizeof(buf), "Scroll: %d", sb->getPos());
                if (scrollLabel)
                    scrollLabel->setText(buf);
                printf("ScrollBar changed: %d\n", sb->getPos());
            }
            return true;
        }

        if (event.type == Aurora::UI::EventType::ListBoxChanged)
        {
            Aurora::UI::ListBox* lb = dynamic_cast<Aurora::UI::ListBox*>(event.caller);
            if (lb)
            {
                printf("ListBox selection changed: %d - '%s'\n",
                       lb->getSelected(), lb->getItemText(lb->getSelected()).c_str());
            }
            return true;
        }

        if (event.type == Aurora::UI::EventType::ListBoxSelectedAgain)
        {
            Aurora::UI::ListBox* lb = dynamic_cast<Aurora::UI::ListBox*>(event.caller);
            if (lb)
            {
                printf("ListBox item selected again: %d - '%s'\n",
                       lb->getSelected(), lb->getItemText(lb->getSelected()).c_str());
            }
            return true;
        }

        if (event.type == Aurora::UI::EventType::ComboBoxChanged)
        {
            Aurora::UI::ComboBox* cb = dynamic_cast<Aurora::UI::ComboBox*>(event.caller);
            if (cb)
            {
                printf("ComboBox changed: %d - '%s'\n",
                       cb->getSelected(), cb->getText().c_str());
            }
            return true;
        }

        return false;
    }
};

int main(int, char**)
{
    Aurora::Platform::SDLPlatformWindow window;
    if (!window.create("GUIDemo", 1280, 720, false))
    {
        Aurora::Log::error("Failed to create window");
        return 1;
    }

    Aurora::GLStateCacheManager& cache = Aurora::GLStateCacheManager::getSingleton();
    cache.initializeCache();

    Aurora::BatchRenderer batch;
    Aurora::BatchRenderer::Config cfg;
    cfg.maxVertices = 65535;
    cfg.maxDrawCalls = 512;
    if (!batch.Init(cfg))
    {
        Aurora::Log::error("BatchRenderer::Init failed");
        return 1;
    }
    batch.Resize(window.getWidth(), window.getHeight());

    Aurora::UI::Environment gui(&batch, window.getWidth(), window.getHeight());
    if (!gui.init())
    {
        Aurora::Log::error("GUIEnvironment::init failed");
        return 1;
    }

    // Button in the center
    Aurora::UI::Button* button = gui.addButton(
        IntRect(540, 335, 200, 50), nullptr, 1, "Clique aqui");

    // Label below it
    Aurora::UI::StaticText* label = gui.addStaticText(
        u8"Configuração → Avançado → Γειά → ←↑→↓ → ★☐☑", IntRect(360, 420, 560, 60), nullptr, 2);

    // CheckBox with a status label
    Aurora::UI::CheckBox* checkBox = gui.addCheckBox(
        IntRect(360, 500, 200, 30), nullptr, 3, u8"Ativar opção");
    Aurora::UI::StaticText* checkLabel = gui.addStaticText(
        "Checkbox: OFF", IntRect(580, 500, 200, 30), nullptr, 4);

    // A draggable window with child widgets
    Aurora::UI::Window* uiWindow = gui.addWindow(
        u8"Janela de teste", IntRect(50, 50, 360, 220), nullptr, 5);

    const int titleBar = uiWindow ? uiWindow->getTitleBarHeight() : 20;
    gui.addStaticText(u8"Texto dentro da janela", IntRect(10, titleBar + 10, 200, 24), uiWindow, 6);
    gui.addButton(IntRect(10, titleBar + 50, 100, 30), uiWindow, 7, u8"OK");

    // Scroll bar demo (horizontal)
    Aurora::UI::ScrollBar* scrollBar = gui.addScrollBar(
        IntRect(360, 560, 300, 24), true, nullptr, 8);
    if (scrollBar)
    {
        scrollBar->setRange(0, 100);
        scrollBar->setPos(25);
    }
    Aurora::UI::StaticText* scrollLabel = gui.addStaticText(
        "Scroll: 25", IntRect(680, 560, 120, 24), nullptr, 9);

    // Scroll bar demo (vertical)
    Aurora::UI::ScrollBar* scrollBarV = gui.addScrollBar(
        IntRect(700, 100, 24, 300), false, nullptr, 10);
    if (scrollBarV)
    {
        scrollBarV->setRange(0, 200);
        scrollBarV->setPos(50);
    }

    // ListBox demo
    Aurora::UI::ListBox* listBox = gui.addListBox(
        IntRect(50, 360, 220, 180), nullptr, 11, true);
    if (listBox)
    {
        listBox->addItem("Opcao 1");
        listBox->addItem("Opcao 2");
        listBox->addItem("Opcao 3");
        listBox->addItem("Opcao 4");
        listBox->addItem("Opcao 5");
        listBox->addItem("Opcao 6");
        listBox->addItem("Opcao 7");
        listBox->addItem("Opcao 8");
        listBox->addItem("Opcao 9");
        listBox->addItem("Opcao 10");
        listBox->setSelected(0);
    }

    // ComboBox demo
    Aurora::UI::ComboBox* comboBox = gui.addComboBox(
        IntRect(50, 560, 220, 28), nullptr, 12);
    if (comboBox)
    {
        comboBox->addItem("Item A");
        comboBox->addItem("Item B");
        comboBox->addItem("Item C");
        comboBox->addItem("Item D");
        comboBox->addItem("Item E");
        comboBox->addItem("Item F");
        comboBox->addItem("Item G");
    }

    DemoReceiver receiver;
    receiver.label = label;
    receiver.checkLabel = checkLabel;
    receiver.scrollLabel = scrollLabel;
    receiver.checkBox = checkBox;
    gui.setEventReceiver(&receiver);

    Clock::time_point last = Clock::now();
    while (window.isOpen())
    {
        Clock::time_point now = Clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;

        window.pollEvents();
        if (window.isMinimized()) continue;

        // Note: pollEvents() already calls Input::Update().
        Vec2 mousePos = Input::GetMousePosition();
        gui.onMouseMove(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y));

        if (Input::IsMousePressed(LEFT))
        {
            gui.onMousePressed(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y), 0);
        }
        if (Input::IsMouseReleased(LEFT))
        {
            gui.onMouseReleased(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y), 0);
        }

        float wheel = Input::GetMouseWheelMoveV();
        if (wheel != 0.0f)
        {
            gui.onMouseWheel(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y),
                              static_cast<int>(wheel));
        }

        gui.update(dt);

        cache.setDepthMask(true);
        glClearColor(0.12f, 0.12f, 0.15f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        const int W = window.getWidth(), H = window.getHeight();

        // 2D UI pass
        Mat4 ortho2D = Mat4::Ortho(0.f, (float)W, (float)H, 0.f, -1.f, 1.f);
        batch.SetProjection(ortho2D);
        batch.SetDepthTest(false);
        batch.SetDepthWrite(false);
        batch.SetBlend(true);
        batch.SetCullFace(false);
        batch.BeginFrame();

        gui.drawAll();

        // Debug: show the font atlas texture
        gui.getSkin()->getFont()->debugDrawAtlas(&batch, 10, 10, W - 20, W);

        batch.EndFrame();
        batch.DrawRenderBatch();

        window.swapBuffers();
    }

    gui.shutdown();
    batch.Shutdown();
    window.destroy();
    return 0;
}
