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
#include "Aurora/UI/Widgets/TabControl.h"
#include "Aurora/UI/Widgets/EditBox.h"
#include "Aurora/UI/Widgets/FileOpenDialog.h"
#include "Aurora/UI/Widgets/Toolbar.h"
#include "Aurora/UI/Widgets/Menu.h"
#include "Aurora/UI/Widgets/ContextMenu.h"
#include "Aurora/Platform/Input.h"
#include "Aurora/UI/EventReceiver.h"
#include "SDLPlatformWindow.h"
#include "SDLClipboardProvider.h"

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
    Aurora::UI::Environment* env = nullptr;
    Aurora::UI::Button* openFileButton = nullptr;
    Aurora::UI::Button* selectFolderButton = nullptr;
    Aurora::UI::Button* openImageButton = nullptr;
    Aurora::UI::StaticText* fileResultLabel = nullptr;
    Aurora::UI::Menu* menu = nullptr;
    Aurora::UI::StaticText* menuResultLabel = nullptr;
    int clickCount = 0;

    virtual bool onEvent(const Aurora::UI::Event& event) override
    {
        if (event.type == Aurora::UI::EventType::ButtonClicked && event.caller == openFileButton)
        {
            if (env)
                env->addFileOpenDialog("Abrir ficheiro", nullptr, -1, ".");
            return true;
        }

        if (event.type == Aurora::UI::EventType::ButtonClicked && event.caller == selectFolderButton)
        {
            if (env)
                env->addSelectFolderDialog("Escolher pasta", nullptr, -1, ".");
            return true;
        }

        if (event.type == Aurora::UI::EventType::ButtonClicked && event.caller == openImageButton)
        {
            if (env)
                env->addImageOpenDialog("Abrir imagem", nullptr, -1, ".");
            return true;
        }

        if (event.type == Aurora::UI::EventType::FileSelected ||
            event.type == Aurora::UI::EventType::DirectorySelected)
        {
            auto* dlg = dynamic_cast<Aurora::UI::FileOpenDialog*>(event.caller);
            if (dlg && fileResultLabel)
            {
                const std::string& picked = event.type == Aurora::UI::EventType::FileSelected
                                                 ? dlg->getFileName()
                                                 : dlg->getDirectoryName();
                fileResultLabel->setText("Picked: " + picked);
                printf("FileOpenDialog: %s\n", picked.c_str());
            }
            return true;
        }

        if (event.type == Aurora::UI::EventType::FileDialogCancelled)
        {
            printf("FileOpenDialog: cancelled\n");
            return true;
        }

        if (event.type == Aurora::UI::EventType::MenuItemSelected)
        {
            Aurora::UI::ContextMenu* menu = dynamic_cast<Aurora::UI::ContextMenu*>(event.caller);
            if (menu)
            {
                int idx = menu->getSelectedItem();
                int cmd = menu->getItemCommandId(idx);
                const std::string& text = menu->getItemText(idx);
                char buf[128];
                snprintf(buf, sizeof(buf), "Menu: %s (cmd=%d)", text.c_str(), cmd);
                if (menuResultLabel)
                    menuResultLabel->setText(buf);
                printf("MenuItemSelected: '%s' cmd=%d\n", text.c_str(), cmd);
            }
            return true;
        }

        if (event.type == Aurora::UI::EventType::MenuClosed)
        {
            printf("Menu closed\n");
            return true;
        }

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

        if (event.type == Aurora::UI::EventType::TabChanged)
        {
            Aurora::UI::TabControl* tc = dynamic_cast<Aurora::UI::TabControl*>(event.caller);
            if (tc)
                printf("Tab changed: active=%d\n", tc->getActiveTab());
            return true;
        }

        if (event.type == Aurora::UI::EventType::TabClosed)
        {
            printf("Tab closed: '%s' (id=%d)\n",
                   event.caller ? event.caller->getText().c_str() : "?",
                   event.caller ? event.caller->getId() : -1);
            return true;
        }

        if (event.type == Aurora::UI::EventType::EditBoxEnter)
        {
            printf("EditBox enter: '%s'\n", event.caller ? event.caller->getText().c_str() : "");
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

    Aurora::Platform::SDLClipboardProvider clipboard;
    gui.setClipboardProvider(&clipboard);

    // Menu bar demo (File / Edit / Help) - sits at the very top of the window.
    Aurora::UI::Menu* menu = gui.addMenu(nullptr, 1000);
    if (menu)
    {
        int fileIdx = menu->addItem("File", 100, true, true);
        Aurora::UI::ContextMenu* fileMenu = menu->getSubMenu(fileIdx);
        if (fileMenu)
        {
            fileMenu->addItem("New", 101);
            fileMenu->addItem("Open", 102);
            fileMenu->addItem("Save", 103);
            fileMenu->addSeparator();
            fileMenu->addItem("Exit", 104);
        }

        int editIdx = menu->addItem("Edit", 200, true, true);
        Aurora::UI::ContextMenu* editMenu = menu->getSubMenu(editIdx);
        if (editMenu)
        {
            editMenu->addItem("Cut", 201);
            editMenu->addItem("Copy", 202);
            editMenu->addItem("Paste", 203);
        }

        int helpIdx = menu->addItem("Help", 300, true, true);
        Aurora::UI::ContextMenu* helpMenu = menu->getSubMenu(helpIdx);
        if (helpMenu)
        {
            helpMenu->addItem("About", 301);
        }
    }

    // Toolbar demo: docks below the menu bar, full width.
    Aurora::UI::Toolbar* toolbar = gui.addToolbar();
    if (toolbar)
    {
        toolbar->addButton(50, "New");
        toolbar->addButton(51, "Open");
        toolbar->addButton(52, "Save");
        toolbar->addSeparator();
        toolbar->addButton(53, "Cut");
        toolbar->addButton(54, "Copy");
        toolbar->addButton(55, "Paste");
    }

    Aurora::UI::StaticText* menuResultLabel = gui.addStaticText(
        "Menu: (none)", IntRect(10, 70, 300, 24), nullptr, 1001);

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

    // TabControl demo: two fixed panels + one closable "document" tab.
    Aurora::UI::TabControl* tabControl = gui.addTabControl(
        IntRect(750, 350, 480, 300), nullptr, 13);
    if (tabControl)
    {
        Aurora::UI::Tab* sceneTab = tabControl->addTab("Scene", 100);
        gui.addStaticText("Hierarquia da cena aqui.", IntRect(10, 10, 300, 24), sceneTab, 101);

        Aurora::UI::Tab* inspectorTab = tabControl->addTab("Inspector", 200);
        gui.addStaticText("Propriedades do objeto aqui.", IntRect(10, 10, 300, 24), inspectorTab, 201);

        Aurora::UI::Tab* docTab = tabControl->addTab("main.cpp", 300, true);
        gui.addStaticText("Conteudo do documento aqui.", IntRect(10, 10, 300, 24), docTab, 301);
    }

    // EditBox demo
    gui.addEditBox(IntRect(50, 640, 300, 28), nullptr, 14, "Edita-me...");

    // FileOpenDialog demo
    Aurora::UI::Button* openFileButton = gui.addButton(
        IntRect(400, 640, 160, 28), nullptr, 15, "Abrir ficheiro...");
    Aurora::UI::StaticText* fileResultLabel = gui.addStaticText(
        "Picked: (none)", IntRect(580, 640, 400, 28), nullptr, 16);

    // Select-folder / image-open dialog demo (same FileOpenDialog, adapted).
    Aurora::UI::Button* selectFolderButton = gui.addButton(
        IntRect(400, 676, 160, 28), nullptr, 17, "Escolher pasta...");
    Aurora::UI::Button* openImageButton = gui.addButton(
        IntRect(580, 676, 160, 28), nullptr, 18, "Abrir imagem...");

    DemoReceiver receiver;
    receiver.label = label;
    receiver.checkLabel = checkLabel;
    receiver.scrollLabel = scrollLabel;
    receiver.checkBox = checkBox;
    receiver.env = &gui;
    receiver.openFileButton = openFileButton;
    receiver.selectFolderButton = selectFolderButton;
    receiver.openImageButton = openImageButton;
    receiver.fileResultLabel = fileResultLabel;
    receiver.menu = menu;
    receiver.menuResultLabel = menuResultLabel;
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

        // Text input (EditBox) — GetCharPressed() pops one queued UTF-8 byte
        // at a time, in original order, so multi-byte characters reassemble
        // correctly on the receiving EditBox.
        int ch;
        while ((ch = Input::GetCharPressed()) != 0)
            gui.onCharacter(ch);

        // Navigation/editing keys used by EditBox and ListBox. Holding a key
        // must keep firing onKeyPressed (standard text-field repeat), not
        // just once on the initial press-down transition.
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
                gui.onKeyPressed(static_cast<int>(key), ctrlHeld);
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
                        gui.onKeyPressed(static_cast<int>(key), ctrlHeld);
                        sKeyHeldTime[i] = kRepeatDelay + (over - kRepeatRate);
                    }
                }
            }
            else
            {
                sKeyHeldTime[i] = 0.0f;
            }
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
        //gui.getSkin()->getFont()->debugDrawAtlas(&batch, 10, 10, W - 20, W);

        batch.EndFrame();
        batch.DrawRenderBatch();

        window.swapBuffers();
    }

    gui.shutdown();
    batch.Shutdown();
    window.destroy();
    return 0;
}
