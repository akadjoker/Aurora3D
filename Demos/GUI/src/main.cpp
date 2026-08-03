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
#include "Aurora/UI/Widgets/RadioButton.h"
#include "Aurora/UI/Widgets/GroupBox.h"
#include "Aurora/UI/Widgets/TreeView.h"
#include "Aurora/UI/Widgets/ProgressBar.h"
#include "Aurora/UI/Widgets/Slider.h"
#include "Aurora/UI/Widgets/Switch.h"
#include "Aurora/UI/Widgets/DragFloat.h"
#include "Aurora/UI/Widgets/PropertyGrid.h"
#include "Aurora/UI/Widgets/Toast.h"
#include "Aurora/UI/Widgets/SidePanel.h"
#include "Aurora/UI/Widgets/BottomPanel.h"
#include "Aurora/UI/Widgets/MessageBox.h"
#include "Aurora/UI/Widgets/Timeline.h"
#include "Aurora/UI/Widgets/Timer.h"
#include "Aurora/UI/Widgets/CircularDial.h"
#include "Aurora/UI/Widgets/StatusBar.h"
#include "Aurora/UI/Widgets/Panel.h"
#include "Aurora/UI/Layout.h"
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
#include "Aurora/Platform/GuiInputBridge.h"
#include "Aurora/UI/EventReceiver.h"
#include "SDLPlatformWindow.h"
#include "SDLClipboardProvider.h"

#include <chrono>
#include <cstdio>

using Clock = std::chrono::steady_clock;

// File-dialog buttons dispatch by id via Environment::on() instead of the
// receiver holding a pointer to each button and comparing event.caller
// against it - plain function pointer + userdata (the Environment), no
// std::function, and it's the same id-keyed shape a scripting bridge would
// use to hook these buttons by id instead of a C++ pointer.
namespace
{
constexpr int kOpenFileButtonId = 15;
constexpr int kSelectFolderButtonId = 17;
constexpr int kOpenImageButtonId = 18;

void OnOpenFileClicked(const Aurora::UI::Event&, void* userdata)
{
    static_cast<Aurora::UI::Environment*>(userdata)->addFileOpenDialog("Abrir ficheiro", nullptr, -1, ".");
}

void OnSelectFolderClicked(const Aurora::UI::Event&, void* userdata)
{
    static_cast<Aurora::UI::Environment*>(userdata)->addSelectFolderDialog("Escolher pasta", nullptr, -1, ".");
}

void OnOpenImageClicked(const Aurora::UI::Event&, void* userdata)
{
    static_cast<Aurora::UI::Environment*>(userdata)->addImageOpenDialog("Abrir imagem", nullptr, -1, ".");
}

// Right-click-to-open for a standalone ContextMenu (as opposed to the bar
// Menu's dropdowns): registered per-widget id via Environment::on() for
// EventType::MousePressed, and dispatched from Environment::onMousePressed()
// itself - Window/ListBox both consume MousePressed for their own drag/
// select handling and never bubble it, so this is the only way a right
// click on them reaches app code at all. Filters on mouseButton itself
// since the same MousePressed id/type slot also sees left clicks.
void OnRightClickOpenMenu(const Aurora::UI::Event& event, void* userdata)
{
    if (event.mouseButton != RIGHT)
        return;
    auto* menu = static_cast<Aurora::UI::ContextMenu*>(userdata);
    IntRect rect = menu->getRelativeRect();
    menu->setRelativeRect(IntRect(event.mouseX, event.mouseY, rect.width, rect.height));
    menu->setVisible(true);
    menu->getEnvironment()->setFocus(menu);
}
} // namespace

class DemoReceiver : public Aurora::UI::EventReceiver
{
public:
    Aurora::UI::StaticText* label;
    Aurora::UI::StaticText* checkLabel;
    Aurora::UI::StaticText* scrollLabel;
    Aurora::UI::CheckBox* checkBox;
    Aurora::UI::StaticText* fileResultLabel = nullptr;
    Aurora::UI::StaticText* menuResultLabel = nullptr;
    Aurora::UI::Environment* gui = nullptr;
    int clickCount = 0;

    virtual bool onEvent(const Aurora::UI::Event& event) override
    {
        if (event.type == Aurora::UI::EventType::FileSelected ||
            event.type == Aurora::UI::EventType::DirectorySelected)
        {
            Aurora::UI::FileOpenDialog* dlg = event.caller && event.caller->getType() == Aurora::UI::ElementType::FileOpenDialog
                ? static_cast<Aurora::UI::FileOpenDialog*>(event.caller) : nullptr;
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
            Aurora::UI::ContextMenu* menu = event.caller &&
                (event.caller->getType() == Aurora::UI::ElementType::ContextMenu ||
                 event.caller->getType() == Aurora::UI::ElementType::Menu)
                ? static_cast<Aurora::UI::ContextMenu*>(event.caller) : nullptr;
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

                if (gui)
                {
                    if (cmd == 401) gui->tileWindows();
                    else if (cmd == 402) gui->minimizeAllWindows();
                    else if (cmd == 403) gui->maximizeAllWindows();
                }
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
            Aurora::UI::ScrollBar* sb = event.caller && event.caller->getType() == Aurora::UI::ElementType::ScrollBar
                ? static_cast<Aurora::UI::ScrollBar*>(event.caller) : nullptr;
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
            Aurora::UI::ListBox* lb = event.caller && event.caller->getType() == Aurora::UI::ElementType::ListBox
                ? static_cast<Aurora::UI::ListBox*>(event.caller) : nullptr;
            if (lb)
            {
                printf("ListBox selection changed: %d - '%s'\n",
                       lb->getSelected(), lb->getItemText(lb->getSelected()).c_str());
            }
            return true;
        }

        if (event.type == Aurora::UI::EventType::ListBoxSelectedAgain)
        {
            Aurora::UI::ListBox* lb = event.caller && event.caller->getType() == Aurora::UI::ElementType::ListBox
                ? static_cast<Aurora::UI::ListBox*>(event.caller) : nullptr;
            if (lb)
            {
                printf("ListBox item selected again: %d - '%s'\n",
                       lb->getSelected(), lb->getItemText(lb->getSelected()).c_str());
            }
            return true;
        }

        if (event.type == Aurora::UI::EventType::ComboBoxChanged)
        {
            Aurora::UI::ComboBox* cb = event.caller && event.caller->getType() == Aurora::UI::ElementType::ComboBox
                ? static_cast<Aurora::UI::ComboBox*>(event.caller) : nullptr;
            if (cb)
            {
                printf("ComboBox changed: %d - '%s'\n",
                       cb->getSelected(), cb->getText().c_str());
            }
            return true;
        }

        if (event.type == Aurora::UI::EventType::TabChanged)
        {
            Aurora::UI::TabControl* tc = event.caller && event.caller->getType() == Aurora::UI::ElementType::TabControl
                ? static_cast<Aurora::UI::TabControl*>(event.caller) : nullptr;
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
    cfg.maxDrawCalls = 24;
    if (!batch.Init(cfg))
    {
        Aurora::Log::error("BatchRenderer::Init failed");
        return 1;
    }
    batch.Resize(window.getWidth(), window.getHeight());

    Aurora::UI::Environment gui(&batch, window.getWidth(), window.getHeight());
    if (!gui.init(Aurora::UI::SkinType::Dark))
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

            // Nested submenu (2 levels deep in the bar menu, on purpose -
            // File > Recent > <file>).
            int recentIdx = fileMenu->addItem("Recent", 105, true, true);
            Aurora::UI::ContextMenu* recentMenu = fileMenu->getSubMenu(recentIdx);
            if (recentMenu)
            {
                recentMenu->addItem("level.scene", 110);
                recentMenu->addItem("sandbox.scene", 111);
                recentMenu->addItem("sponza.scene", 112);
            }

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

        // Qt/Windows-style batch window commands.
        int windowIdx = menu->addItem("Window", 400, true, true);
        Aurora::UI::ContextMenu* windowMenu = menu->getSubMenu(windowIdx);
        if (windowMenu)
        {
            windowMenu->addItem("Tile", 401);
            windowMenu->addItem("Minimize All", 402);
            windowMenu->addItem("Maximize All", 403);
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

    // SidePanel demo: docks to the screen edge (below the menu/toolbar),
    // stretches to fill the height (top+bottom anchors), collapses to a
    // thin handle strip on click - the "tree on the left, properties on
    // the right, both foldable" layout. Content here is just a few
    // buttons via stackContentVertically() as a placeholder for whatever
    // a real editor would put in there (e.g. the TreeView/PropertyGrid
    // from the "Scene & Lists"/"Inspector" windows below, once this
    // pattern is confirmed to feel right).
    Aurora::UI::SidePanel* leftPanel = gui.addSidePanel(
        Aurora::UI::DockSide::Left, 200, nullptr, 2100, "Scene");
    if (leftPanel)
    {
        Aurora::UI::Element* content = leftPanel->getContentArea();
        gui.addButton(IntRect(0, 0, 100, 26), content, 2101, "Player");
        gui.addButton(IntRect(0, 0, 100, 26), content, 2102, "Environment");
        gui.addButton(IntRect(0, 0, 100, 26), content, 2103, "MainCamera");
        leftPanel->stackContentVertically();
    }

    Aurora::UI::SidePanel* rightPanel = gui.addSidePanel(
        Aurora::UI::DockSide::Right, 200, nullptr, 2110, "Inspector");
    if (rightPanel)
    {
        Aurora::UI::Element* content = rightPanel->getContentArea();
        gui.addStaticText("Name: Player", IntRect(0, 0, 180, 24), content, 2111);
        gui.addStaticText("Health: 100", IntRect(0, 0, 180, 24), content, 2112);
        rightPanel->stackContentVertically();
    }

    // BottomPanel: docked to the bottom edge, narrows itself to fit
    // between leftPanel/rightPanel above (and widens automatically when
    // either one is collapsed) - collapse/expand it (or either side panel)
    // to see the widths react live, no docking system needed for this.
    Aurora::UI::BottomPanel* bottomPanel = gui.addBottomPanel(140, nullptr, 2120, "Output");
    if (bottomPanel)
    {
        Aurora::UI::Element* content = bottomPanel->getContentArea();
        gui.addStaticText("[12:00:01] Scene loaded.", IntRect(0, 0, 260, 24), content, 2121);
        gui.addStaticText("[12:00:02] 3 warnings.", IntRect(0, 0, 260, 24), content, 2122);
        bottomPanel->stackContentHorizontally();
    }

    // Everything below used to sit directly on the root, all overlapping -
    // impossible to test one thing without the rest in the way. Each demo
    // group now lives in its own draggable Window (drag/minimize/close
    // already work), so you can spread them out or minimize what you're
    // not testing right now.

    // ---- Window: Basic widgets (Button/StaticText/TextAlign/ComboBox) ----
    Aurora::UI::Window* basicWin = gui.addWindow(
        "Basic Widgets", IntRect(20, 80, 440, 420), nullptr, 2000);
    int basicTop = basicWin ? basicWin->getTitleBarHeight() : 20;

    Aurora::UI::Button* button = gui.addButton(
        IntRect(20, basicTop + 10, 200, 50), basicWin, 1, "Clique aqui");

    Aurora::UI::StaticText* label = gui.addStaticText(
        u8"Configuração → Avançado → Γειά → ←↑→↓ → ★☐☑",
        IntRect(20, basicTop + 70, 400, 60), basicWin, 2);

    // TextAlign demo: same three-line block, Left/Center/Right.
    Aurora::UI::StaticText* alignLeft = gui.addStaticText(
        "Align: Left", IntRect(20, basicTop + 140, 300, 24), basicWin, 40);
    Aurora::UI::StaticText* alignCenter = gui.addStaticText(
        "Align: Center", IntRect(20, basicTop + 165, 300, 24), basicWin, 41);
    Aurora::UI::StaticText* alignRight = gui.addStaticText(
        "Align: Right", IntRect(20, basicTop + 190, 300, 24), basicWin, 42);
    if (alignLeft) alignLeft->setTextAlign(Aurora::UI::TextAlign::Left);
    if (alignCenter) alignCenter->setTextAlign(Aurora::UI::TextAlign::Center);
    if (alignRight) alignRight->setTextAlign(Aurora::UI::TextAlign::Right);

    Aurora::UI::ComboBox* comboBox = gui.addComboBox(
        IntRect(20, basicTop + 230, 220, 28), basicWin, 12);
    if (comboBox)
    {
        comboBox->addItem("Item A");
        comboBox->addItem("Item B");
        comboBox->addItem("Item C");
        comboBox->addItem("Item D");
        comboBox->addItem("Item E");
        comboBox->addItem("Item F");
        comboBox->addItem("Item G");
        comboBox->setTextAlign(Aurora::UI::TextAlign::Center); // demo: default is Left
    }

    // Toast demo: 3 buttons, one per common severity.
    gui.addButton(IntRect(20, basicTop + 270, 100, 28), basicWin, 90, "Info");
    gui.addButton(IntRect(130, basicTop + 270, 100, 28), basicWin, 91, "Success");
    gui.addButton(IntRect(240, basicTop + 270, 100, 28), basicWin, 92, "Error");
    gui.on(90, Aurora::UI::EventType::ButtonClicked, [](const Aurora::UI::Event&, void* env) {
        static_cast<Aurora::UI::Environment*>(env)->showToast("Ficheiro guardado.", Aurora::UI::ToastSeverity::Info);
    }, &gui);
    gui.on(91, Aurora::UI::EventType::ButtonClicked, [](const Aurora::UI::Event&, void* env) {
        static_cast<Aurora::UI::Environment*>(env)->showToast("Operação concluída com sucesso!", Aurora::UI::ToastSeverity::Success);
    }, &gui);
    gui.on(92, Aurora::UI::EventType::ButtonClicked, [](const Aurora::UI::Event&, void* env) {
        static_cast<Aurora::UI::Environment*>(env)->showToast("Falha ao ligar ao servidor.", Aurora::UI::ToastSeverity::Error, 5.0f);
    }, &gui);

    // MessageBox demo: 2 buttons, one Ok-only info box, one Yes/No
    // confirmation - both fire EventType::DialogResult (matched by the
    // dialog's id, same as any other widget callback) reporting which
    // button was pressed via a Toast.
    gui.addButton(IntRect(20, basicTop + 310, 100, 28), basicWin, 93, "Message");
    gui.addButton(IntRect(130, basicTop + 310, 100, 28), basicWin, 94, "Confirm?");
    gui.on(93, Aurora::UI::EventType::ButtonClicked, [](const Aurora::UI::Event&, void* env) {
        static_cast<Aurora::UI::Environment*>(env)->addMessageBox(
            "Aviso", "Esta e uma mensagem de exemplo, longa o suficiente para demonstrar o word-wrap automatico do MessageBox.",
            Aurora::UI::MessageBoxButtons::Ok, nullptr, 95);
    }, &gui);
    gui.on(94, Aurora::UI::EventType::ButtonClicked, [](const Aurora::UI::Event&, void* env) {
        static_cast<Aurora::UI::Environment*>(env)->addMessageBox(
            "Confirmar", "Deseja continuar a operacao?",
            Aurora::UI::MessageBoxButtons::Yes | Aurora::UI::MessageBoxButtons::No, nullptr, 96);
    }, &gui);
    gui.on(95, Aurora::UI::EventType::DialogResult, [](const Aurora::UI::Event&, void* env) {
        static_cast<Aurora::UI::Environment*>(env)->showToast("Mensagem fechada.", Aurora::UI::ToastSeverity::Info);
    }, &gui);
    gui.on(96, Aurora::UI::EventType::DialogResult, [](const Aurora::UI::Event& event, void* env) {
        bool yes = event.mouseButton == static_cast<int>(Aurora::UI::MessageBoxButtons::Yes);
        static_cast<Aurora::UI::Environment*>(env)->showToast(
            yes ? "Confirmado." : "Cancelado.",
            yes ? Aurora::UI::ToastSeverity::Success : Aurora::UI::ToastSeverity::Warning);
    }, &gui);

    // Modal "Settings" window demo: no new widget needed - a plain Window
    // with setModal(true) (the same overlay mechanism MessageBox uses) and
    // its minimize button hidden, holding arbitrary content (here a Slider
    // and a Switch) instead of MessageBox's fixed message+buttons layout.
    // Closed via its own "Fechar" button, same as any Window.
    gui.addButton(IntRect(20, basicTop + 350, 100, 28), basicWin, 97, "Settings...");
    gui.on(97, Aurora::UI::EventType::ButtonClicked, [](const Aurora::UI::Event&, void* env) {
        Aurora::UI::Environment* e = static_cast<Aurora::UI::Environment*>(env);
        Aurora::UI::Window* settings = e->addWindow("Settings", IntRect(230, 140, 260, 160), nullptr, 98, /*modal=*/true);
        settings->setShowMinimizeButton(false);
        int top = settings->getTitleBarHeight();
        e->addStaticText("Volume", IntRect(10, top + 10, 100, 20), settings);
        e->addSlider(IntRect(10, top + 32, 240, 20), true, settings, 981);
        e->addStaticText("Vsync", IntRect(10, top + 62, 100, 20), settings);
        e->addSwitch(IntRect(120, top + 60, 44, 22), settings, 982);
        Aurora::UI::Button* closeBtn = e->addButton(IntRect(80, top + 100, 100, 28), settings, 983, "Fechar");
        e->on(983, Aurora::UI::EventType::ButtonClicked, [](const Aurora::UI::Event& event, void*) {
            static_cast<Aurora::UI::Window*>(event.caller->getParent())->close();
        }, nullptr);
        (void)closeBtn;
    }, &gui);

    // ---- Window: Selection & Values (RadioButton/GroupBox/ProgressBar/Slider/Switch/DragFloat) ----
    Aurora::UI::Window* valuesWin = gui.addWindow(
        "Selection & Values", IntRect(480, 80, 260, 480), nullptr, 2001);
    int valuesTop = valuesWin ? valuesWin->getTitleBarHeight() : 20;

    // RadioButton demo: 3 mutually-exclusive options inside a GroupBox -
    // the GroupBox is the exclusivity scope (siblings under it compete),
    // same convention as Win32/Qt.
    Aurora::UI::GroupBox* radioGroup = gui.addGroupBox(
        IntRect(10, valuesTop + 10, 220, 140), valuesWin, 43, "Qualidade");
    if (radioGroup)
    {
        int top = radioGroup->getContentTop();
        Aurora::UI::RadioButton* low = gui.addRadioButton(
            IntRect(10, top + 10, 180, 24), radioGroup, 44, "Baixa");
        Aurora::UI::RadioButton* med = gui.addRadioButton(
            IntRect(10, top + 40, 180, 24), radioGroup, 45, "Media");
        gui.addRadioButton(IntRect(10, top + 70, 180, 24), radioGroup, 46, "Alta");
        if (med) med->setChecked(true);
        (void)low;
    }

    Aurora::UI::ProgressBar* progressBar = gui.addProgressBar(
        IntRect(10, valuesTop + 165, 220, 18), true, valuesWin, 47);
    if (progressBar) progressBar->setFraction(0.65f);

    Aurora::UI::Slider* slider = gui.addSlider(
        IntRect(10, valuesTop + 195, 220, 18), true, valuesWin, 48);
    if (slider)
    {
        slider->setRange(0.0f, 100.0f);
        slider->setValue(35.0f);
    }

    Aurora::UI::Switch* toggleSwitch = gui.addSwitch(
        IntRect(10, valuesTop + 225, 46, 24), valuesWin, 49);
    if (toggleSwitch)
    {
        toggleSwitch->setText("Vsync");
        toggleSwitch->setChecked(true);
    }

    Aurora::UI::DragFloat* dragFloat = gui.addDragFloat(
        IntRect(10, valuesTop + 260, 100, 24), valuesWin, 51);
    if (dragFloat)
    {
        dragFloat->setValue(1.0f);
        dragFloat->setSpeed(0.01f);
    }

    // Panel + VerticalLayout demo: unlike SidePanel/StatusBar's content
    // areas (a plain Element you must remember to re-stack by calling
    // stackContentVertically()/stackContentHorizontally() by hand), a
    // Panel with a Layout set re-applies it automatically on every
    // addButton() below - no explicit relayout call anywhere in this block.
    Aurora::UI::Panel* panelDemo = gui.addPanel(IntRect(10, valuesTop + 300, 220, 130), valuesWin, 52);
    if (panelDemo)
    {
        panelDemo->setDrawBackground(true);
        panelDemo->setLayout(new Aurora::UI::VerticalLayout(6, 6));
        gui.addButton(IntRect(0, 0, 100, 24), panelDemo, 53, "One");
        gui.addButton(IntRect(0, 0, 100, 24), panelDemo, 54, "Two");
        gui.addButton(IntRect(0, 0, 100, 24), panelDemo, 55, "Three");
    }

    // ---- Window: Window-drag/right-click-context-menu test ----
    Aurora::UI::Window* uiWindow = gui.addWindow(
        u8"Janela de teste", IntRect(20, 480, 360, 220), nullptr, 5);

    const int titleBar = uiWindow ? uiWindow->getTitleBarHeight() : 20;
    gui.addStaticText(u8"Texto dentro da janela", IntRect(10, titleBar + 10, 200, 24), uiWindow, 6);
    gui.addButton(IntRect(10, titleBar + 50, 100, 30), uiWindow, 7, "OK");

    // Right-click context menu on the window's empty area - a standalone
    // ContextMenu (not a bar dropdown), with its own nested submenu, to
    // exercise that path separately from the File/Edit/Help bar above.
    Aurora::UI::ContextMenu* windowMenu = gui.addContextMenu(IntRect(0, 0, 140, 10), nullptr, 20);
    if (windowMenu && uiWindow)
    {
        windowMenu->addItem("Fechar janela", 401);
        windowMenu->addItem("Minimizar", 402);
        windowMenu->addSeparator();
        int viewIdx = windowMenu->addItem("Ver", 403, true, true);
        Aurora::UI::ContextMenu* viewMenu = windowMenu->getSubMenu(viewIdx);
        if (viewMenu)
        {
            viewMenu->addItem("Grelha", 410);
            viewMenu->addItem("Réguas", 411);
        }
        windowMenu->setVisible(false);
        gui.on(uiWindow->getId(), Aurora::UI::EventType::MousePressed, OnRightClickOpenMenu, windowMenu);
    }

    // ---- Window: Scene tree + plain list, side by side (not stacked - a
    // narrow window with everything piled vertically left no room for any
    // of them). ----
    Aurora::UI::Window* listsWin = gui.addWindow(
        "Scene & Lists", IntRect(770, 80, 460, 300), nullptr, 2002);
    int listsTop = listsWin ? listsWin->getTitleBarHeight() : 20;

    // TreeView demo: a small Unity/Godot-style scene hierarchy - some
    // items have children (collapsible via the arrow), some are leaves.
    Aurora::UI::TreeView* sceneTree = gui.addTreeView(
        IntRect(10, listsTop + 10, 210, 240), listsWin, 60, true);
    if (sceneTree)
    {
        int scene = sceneTree->addItem("Scene");
        int player = sceneTree->addItem("Player", scene);
        sceneTree->addItem("Mesh", player);
        sceneTree->addItem("Collider", player);
        int env = sceneTree->addItem("Environment", scene);
        sceneTree->addItem("Ground", env);
        sceneTree->addItem("Trees", env);
        sceneTree->addItem("MainCamera", scene);
        sceneTree->addItem("DirectionalLight", scene);
        sceneTree->setExpanded(env, false); // starts collapsed, to show both states at once
        sceneTree->setSelected(player);

        // Pinned to the left edge, stretches vertically with the window
        // (horizontal split with the ListBox stays fixed - anchors don't
        // do proportional splitting, just edge-pinning/stretching).
        sceneTree->setAnchors(true, true, false, true);
    }

    // ListBox demo
    Aurora::UI::ListBox* listBox = gui.addListBox(
        IntRect(230, listsTop + 10, 210, 240), listsWin, 11, true);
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

        // Pinned to the right edge, stretches vertically with the window.
        listBox->setAnchors(false, true, true, true);

        // Right-click context menu on the ListBox - unlike the Window,
        // ListBox has no child Elements of its own, so every right click
        // anywhere inside it resolves straight to the ListBox itself.
        Aurora::UI::ContextMenu* listMenu = gui.addContextMenu(IntRect(0, 0, 140, 10), nullptr, 21);
        if (listMenu)
        {
            listMenu->addItem("Adicionar item", 501);
            listMenu->addItem("Remover selecionado", 502);
            listMenu->addSeparator();
            int sortIdx = listMenu->addItem("Ordenar", 503, true, true);
            Aurora::UI::ContextMenu* sortMenu = listMenu->getSubMenu(sortIdx);
            if (sortMenu)
            {
                sortMenu->addItem("A-Z", 510);
                sortMenu->addItem("Z-A", 511);
            }
            listMenu->setVisible(false);
            gui.on(listBox->getId(), Aurora::UI::EventType::MousePressed, OnRightClickOpenMenu, listMenu);
        }
    }

    // ---- Window: Inspector - its own window, wide enough that the
    // Position Vec3 row's X/Y/Z fields have real room instead of being
    // squeezed together. ----
    Aurora::UI::Window* inspectorWin = gui.addWindow(
        "Inspector", IntRect(770, 400, 400, 320), nullptr, 2004);
    int inspectorTop = inspectorWin ? inspectorWin->getTitleBarHeight() : 20;

    // PropertyGrid demo: a Unity-style inspector for "Player" - one row
    // per field, the right widget picked per type automatically.
    Aurora::UI::PropertyGrid* inspector = gui.addPropertyGrid(
        IntRect(10, inspectorTop + 10, 380, 260), inspectorWin, 61);
    if (inspector)
    {
        inspector->addString("Name", "Player");
        inspector->addBool("Active", true);
        inspector->addFloatRange("Health", 100.0f, 0.0f, 100.0f);
        inspector->addVec3("Position", Vec3(0.0f, 1.0f, 0.0f));
        inspector->addEnum("Team", {"Red", "Blue", "Neutral"}, 0);
        inspector->addColor("Tint", Color(255, 140, 40, 255));

        // Only widget in this window - stretch to fill it on every edge,
        // so the Inspector actually uses the extra room after maximizing.
        inspector->setAnchors(true, true, true, true);
    }

    // // TabControl demo: two fixed panels + one closable "document" tab.
    // Aurora::UI::TabControl* tabControl = gui.addTabControl(
    //     IntRect(750, 350, 480, 300), nullptr, 13);
    // if (tabControl)
    // {
    //     Aurora::UI::Tab* sceneTab = tabControl->addTab("Scene", 100);
    //     gui.addStaticText("Hierarquia da cena aqui.", IntRect(10, 10, 300, 24), sceneTab, 101);

    //     Aurora::UI::Tab* inspectorTab = tabControl->addTab("Inspector", 200);
    //     gui.addStaticText("Propriedades do objeto aqui.", IntRect(10, 10, 300, 24), inspectorTab, 201);

    //     Aurora::UI::Tab* docTab = tabControl->addTab("main.cpp", 300, true);
    //     gui.addStaticText("Conteudo do documento aqui.", IntRect(10, 10, 300, 24), docTab, 301);
    // }

    // ---- Window: File Dialogs (EditBox + FileOpenDialog buttons) ----
    Aurora::UI::Window* filesWin = gui.addWindow(
        "File Dialogs", IntRect(410, 480, 460, 180), nullptr, 2003);
    int filesTop = filesWin ? filesWin->getTitleBarHeight() : 20;

    gui.addEditBox(IntRect(10, filesTop + 10, 300, 28), filesWin, 14, "Edita-me...");

    gui.addButton(IntRect(10, filesTop + 50, 160, 28), filesWin, kOpenFileButtonId, "Abrir ficheiro...");
    Aurora::UI::StaticText* fileResultLabel = gui.addStaticText(
        "Picked: (none)", IntRect(180, filesTop + 50, 260, 28), filesWin, 16);

    gui.addButton(IntRect(10, filesTop + 86, 160, 28), filesWin, kSelectFolderButtonId, "Escolher pasta...");
    gui.addButton(IntRect(180, filesTop + 86, 160, 28), filesWin, kOpenImageButtonId, "Abrir imagem...");

    gui.on(kOpenFileButtonId, Aurora::UI::EventType::ButtonClicked, OnOpenFileClicked, &gui);
    gui.on(kSelectFolderButtonId, Aurora::UI::EventType::ButtonClicked, OnSelectFolderClicked, &gui);
    gui.on(kOpenImageButtonId, Aurora::UI::EventType::ButtonClicked, OnOpenImageClicked, &gui);

    // ---- Window: Animation Timeline ----
    // Driven externally, same convention as Slider/DragFloat: the caller
    // (here, just this demo) owns setDuration()/setTime(), and feeds each
    // track's keyframes via Track::setKeyframes()/addKeyframe().
    // reads user-driven scrubs back via EventType::TimelineChanged +
    // getTime(). No Scene/AnimationClip dependency in Aurora::UI itself.
    Aurora::UI::Window* timelineWin = gui.addWindow(
        "Animation Timeline", IntRect(20, 610, 1210, 190), nullptr, 2005);
    int timelineTop = timelineWin ? timelineWin->getTitleBarHeight() : 20;

    Aurora::UI::Timeline* timeline = gui.addTimeline(
        IntRect(10, timelineTop + 10, 1190, 4 * 22 + 24), timelineWin, 99);
    if (timeline)
    {
        timeline->setDuration(2.5f);
        Aurora::UI::Timeline::Track& rootTrack = timeline->addTrack("Root Position");
        rootTrack.setKeyframes({0.0f, 0.5f, 1.2f, 2.5f});
        Aurora::UI::Timeline::Track& spineTrack = timeline->addTrack("Spine Rotation");
        spineTrack.setKeyframes({0.0f, 0.8f, 1.6f, 2.0f, 2.5f});
        Aurora::UI::Timeline::Track& handTrack = timeline->addTrack("Hand.R Position");
        handTrack.setKeyframes({0.2f, 1.0f, 2.1f});
    }
    (void)timeline;

    // ---- Window: Timer demo ----
    // Self-updating stopwatch/countdown widget. start()/stop()/reset() are
    // driven by the app; the widget's own update(dt) advances the display.
    Aurora::UI::Window* timerWin = gui.addWindow(
        "Timer", IntRect(20, 460, 240, 140), nullptr, 2012);
    if (timerWin)
    {
        int timerTop = timerWin->getTitleBarHeight();
        Aurora::UI::Timer* timer = gui.addTimer(
            IntRect(10, timerTop + 10, 220, 40), timerWin, 2013);
        Aurora::UI::StaticText* timerState = gui.addStaticText(
            "Running", IntRect(10, timerTop + 56, 160, 24), timerWin, 2016);
        Aurora::UI::Button* timerReset = gui.addButton(
            IntRect(170, timerTop + 54, 60, 26), timerWin, 2017, "Reset");
        (void)timerReset;

        if (timer)
        {
            timer->setMode(Aurora::UI::TimerMode::Stopwatch);
            timer->setDuration(60.0f);
            timer->start();

            struct TimerCtx { Aurora::UI::Timer* timer; Aurora::UI::StaticText* label; };
            static TimerCtx ctx = { timer, timerState };
            gui.on(2013, Aurora::UI::EventType::TimerFinished, [](const Aurora::UI::Event&, void* data) {
                TimerCtx* c = static_cast<TimerCtx*>(data);
                if (c->label)
                    c->label->setText("Finished");
            }, &ctx);
        }
        (void)timer;
    }

    // ---- Window: Circular Dial demo ----
    // Four dials in a 2x2 grid, each using a different visual style to show
    // the range of looks the widget supports (ticks, segmented ring, etc.).
    Aurora::UI::Window* dialWin = gui.addWindow(
        "Dial", IntRect(280, 360, 340, 340), nullptr, 2014);
    if (dialWin)
    {
        int dialTop = dialWin->getTitleBarHeight();
        int dialSize = 130;
        int gap = 10;
        int leftX = 20;
        int midX = leftX + dialSize + gap;
        int row0Y = dialTop + 10;
        int row1Y = row0Y + dialSize + gap + 20; // extra vertical room for labels

        Aurora::UI::CircularDial* d1 = gui.addCircularDial(
            IntRect(leftX, row0Y, dialSize, dialSize), dialWin, 2015);
        Aurora::UI::CircularDial* d2 = gui.addCircularDial(
            IntRect(midX, row0Y, dialSize, dialSize), dialWin, 2115);
        Aurora::UI::CircularDial* d3 = gui.addCircularDial(
            IntRect(leftX, row1Y, dialSize, dialSize), dialWin, 2215);
        Aurora::UI::CircularDial* d4 = gui.addCircularDial(
            IntRect(midX, row1Y, dialSize, dialSize), dialWin, 2315);

        if (d1)
        {
            d1->setRange(0.0f, 100.0f);
            d1->setValue(89.66f);
            d1->setActiveColor(Color(0, 255, 180, 255));
            d1->setInactiveColor(Color(80, 80, 80, 255));
            d1->setTickCount(40);
        }
        if (d2)
        {
            d2->setRange(0.0f, 100.0f);
            d2->setValue(70.3f);
            d2->setActiveColor(Color(255, 100, 220, 255));
            d2->setInactiveColor(Color(120, 120, 120, 255));
            d2->setTickCount(36);
        }
        if (d3)
        {
            d3->setRange(0.0f, 100.0f);
            d3->setValue(75.0f);
            d3->setActiveColor(Color(255, 230, 80, 255));
            d3->setInactiveColor(Color(120, 120, 120, 255));
            d3->setTickCount(32);
        }
        if (d4)
        {
            d4->setRange(0.0f, 100.0f);
            d4->setValue(72.0f);
            d4->setDialStyle(Aurora::UI::DialStyle::SegmentedRing);
            d4->setActiveColor(Color(0, 255, 0, 255));
            d4->setInactiveColor(Color(140, 140, 140, 255));
            d4->setTickCount(28);
            d4->setShowNeedle(false);
        }
        (void)d1; (void)d2; (void)d3; (void)d4;

        Aurora::UI::StaticText* dialValue = gui.addStaticText(
            "Drag any dial", IntRect(20, dialTop + 2 * dialSize + 2 * gap + 30,
                                     300, 24), dialWin, 2018);
        (void)dialValue;
    }

    // ---- StatusBar: VSCode-style, docked to the bottom edge, full width ----
    // 24px now actually fits: BitmapFont/Font used to ignore the requested
    // fontSize entirely for the TTF path (always drew/measured at the
    // baked-atlas size, 24px here) - now that drawText()/getTextWidth()/
    // getLineHeight() genuinely scale by size/mSizePixels, StaticText's
    // fontSize=16 renders at its real ~19px line height, not ~29px.
    Aurora::UI::StatusBar* statusBar = gui.addStatusBar(26, nullptr, 2006);
    if (statusBar)
    {
        Aurora::UI::Element* content = statusBar->getContentArea();
        gui.addStaticText("Aurora3D", IntRect(0, 0, 90, 26), content, 2007);
        gui.addStaticText("|", IntRect(0, 0, 10, 26), content, 2008);
        gui.addStaticText("main*", IntRect(0, 0, 60, 26), content, 2009);
        gui.addStaticText("|", IntRect(0, 0, 10, 26), content, 2010);
        gui.addStaticText("UTF-8", IntRect(0, 0, 60, 26), content, 2011);
        statusBar->stackContentHorizontally(2, 10);
    }

    DemoReceiver receiver;
    receiver.label = label;

    receiver.fileResultLabel = fileResultLabel;
    receiver.menuResultLabel = menuResultLabel;
    receiver.gui = &gui;
    gui.setEventReceiver(&receiver);

    Clock::time_point last = Clock::now();
    while (window.isOpen())
    {
        Clock::time_point now = Clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;

        window.pollEvents();
        if (window.isMinimized()) continue;


        static int lastWindowW = -1, lastWindowH = -1;
        window.consumeResized();
        int curW = window.getWidth(), curH = window.getHeight();
        if (curW != lastWindowW || curH != lastWindowH)
        {
            lastWindowW = curW;
            lastWindowH = curH;
            cache.setGLViewport(0, 0, curW, curH);
            gui.setScreenSize(curW, curH);
        }

        Aurora::Platform::FeedGuiInput(gui, dt);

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
