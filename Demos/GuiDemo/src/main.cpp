/** ****************************************************************************
  GuiDemo - banco de ensaio visual do Aurora::UI.

  Ao contrario do GUISmokeTest (que abre uma janela mas corre tudo com
  chamadas sinteticas e sai logo), isto e uma aplicacao a serio: monta o
  chrome completo (menu, toolbar, side panel, bottom panel, status bar) e
  abre varias janelas ao mesmo tempo, cada uma com um grupo de widgets, para
  se poder olhar para a GUI - clicar, arrastar, redimensionar - e ver se ela
  se comporta.

  As janelas ficam numa grelha 3x3 dentro do workspace (a area que sobra
  depois do chrome), por isso nenhuma cai debaixo do menu/toolbar/paineis:

    1 Basic widgets     Button, push button, CheckBox, RadioButton, GroupBox,
                        Switch
    2 Values & dials    Slider (H e V), ProgressBar (H e V), DragFloat,
                        CircularDial - o slider conduz a barra e o readout
    3 Lists             ListBox, ComboBox, TreeView, ScrollBar
    4 Tabs & text       TabControl (3 tabs), EditBox, EditBox de password
    5 Properties        PropertyGrid (string/bool/float/int/enum/vec3/color)
    6 Animation         Timeline com keyframes, Timer stopwatch e countdown
    7 Vectors & colour  VectorField (3 e 4 componentes), ColorField
    8 Panels & groups   Panel com layout automatico (stackVertically),
                        GroupBox com RadioButton e CheckBox

  O chrome tambem testa o docking: SidePanel a esquerda e BottomPanel por
  cima da StatusBar, ambos a acomodarem os paineis que existem a volta. O
  "Output" (bottom panel) e um log de tudo o que se clica aqui.

  Menu: File (nova janela, abrir ficheiro, sair), Windows (tile/minimize/
  maximize/mostrar/esconder todas), View (ligar/desligar paineis, toast),
  Help (About - MessageBox modal). A toolbar duplica os comandos principais.

  Skins: os quatro SkinType escolhem-se no arranque, porque o Environment so
  constroi o Skin dentro do init() - passa-se o nome como primeiro argumento:

      ./bin/GuiDemo dark

  Sem argumento arranca em Classic.
**************************************************************************** */
#include "Aurora/Log.h"
#include "Aurora/Batch.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Platform/Device.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Event.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/UI/Types.h"
#include "Aurora/UI/Widgets/Button.h"
#include "Aurora/UI/Widgets/StaticText.h"
#include "Aurora/UI/Widgets/CheckBox.h"
#include "Aurora/UI/Widgets/CircularDial.h"
#include "Aurora/UI/Widgets/RadioButton.h"
#include "Aurora/UI/Widgets/GroupBox.h"
#include "Aurora/UI/Widgets/Window.h"
#include "Aurora/UI/Widgets/Panel.h"
#include "Aurora/UI/Widgets/ScrollBar.h"
#include "Aurora/UI/Widgets/Slider.h"
#include "Aurora/UI/Widgets/ProgressBar.h"
#include "Aurora/UI/Widgets/Switch.h"
#include "Aurora/UI/Widgets/DragFloat.h"
#include "Aurora/UI/Widgets/PropertyGrid.h"
#include "Aurora/UI/Widgets/VectorField.h"
#include "Aurora/UI/Widgets/ColorField.h"
#include "Aurora/UI/Widgets/ListBox.h"
#include "Aurora/UI/Widgets/TreeView.h"
#include "Aurora/UI/Widgets/ComboBox.h"
#include "Aurora/UI/Widgets/TabControl.h"
#include "Aurora/UI/Widgets/EditBox.h"
#include "Aurora/UI/Widgets/FileOpenDialog.h"
#include "Aurora/UI/Widgets/Toolbar.h"
#include "Aurora/UI/Widgets/ContextMenu.h"
#include "Aurora/UI/Widgets/Menu.h"
#include "Aurora/UI/Widgets/Toast.h"
#include "Aurora/UI/Widgets/SidePanel.h"
#include "Aurora/UI/Widgets/BottomPanel.h"
#include "Aurora/UI/Widgets/MessageBox.h"
#include "Aurora/UI/Widgets/Timeline.h"
#include "Aurora/UI/Widgets/Timer.h"
#include "Aurora/UI/Widgets/StatusBar.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace Aurora;
using namespace Aurora::UI;

namespace
{

// -- Comandos do menu / da toolbar -------------------------------------------
// Ids proprios (nao sao ids de elementos) so para nao depender da posicao do
// item dentro do menu.
enum GuiCommand
{
    CMD_NEW_WINDOW = 1,
    CMD_OPEN_FILE,
    CMD_EXIT,
    CMD_TILE_WINDOWS,
    CMD_MINIMIZE_ALL,
    CMD_MAXIMIZE_ALL,
    CMD_SHOW_ALL_WINDOWS,
    CMD_HIDE_ALL_WINDOWS,
    CMD_TOGGLE_SIDE_PANEL,
    CMD_TOGGLE_OUTPUT_PANEL,
    CMD_TOAST,
    CMD_ABOUT,
};

// -- Ids de elementos --------------------------------------------------------
enum ElementId
{
    // chrome
    ID_MENU_BAR = 1000,
    ID_TOOLBAR,
    ID_MENU_FILE,
    ID_MENU_WINDOWS,
    ID_MENU_VIEW,
    ID_MENU_HELP,
    ID_TOOL_TILE,
    ID_TOOL_MINIMIZE,
    ID_TOOL_MAXIMIZE,
    ID_TOOL_MSGBOX,
    ID_TOOL_FILE,
    ID_TOOL_TOAST,
    ID_TOOL_SIDE_PANEL,

    // side panel + bottom panel + status bar
    ID_SIDE_PANEL = 1100,
    ID_SIDE_TITLE,
    ID_SIDE_SWITCH,
    ID_SIDE_SWITCH_READOUT,
    ID_SIDE_SLIDER_LABEL,
    ID_SIDE_SLIDER,
    ID_SIDE_COMBO,
    ID_SIDE_EDIT,
    ID_SIDE_CHECK,
    ID_SIDE_BTN_MSGBOX,
    ID_SIDE_BTN_FILE,
    ID_SIDE_BTN_TOAST,
    ID_OUTPUT_PANEL,
    ID_OUTPUT_LOG,
    ID_STATUS_BAR,
    ID_STATUS_LEFT,
    ID_STATUS_RIGHT,

    // janelas do demo, 100 ids reservados para cada
    ID_WIN_BASIC = 2000,
    ID_BASIC_BTN_CLICK,
    ID_BASIC_BTN_PUSH,
    ID_BASIC_CHECK_0,
    ID_BASIC_CHECK_1,
    ID_BASIC_CHECK_2,
    ID_BASIC_RADIO_LABEL,
    ID_BASIC_RADIO_0,
    ID_BASIC_RADIO_1,
    ID_BASIC_RADIO_2,
    ID_BASIC_SWITCH,
    ID_BASIC_READOUT,
    ID_BASIC_GROUP,
    ID_BASIC_GROUP_CHECK_0,
    ID_BASIC_GROUP_CHECK_1,

    ID_WIN_VALUES = 2100,
    ID_VALUES_LABEL,
    ID_VALUES_SLIDER_H,
    ID_VALUES_PROGRESS_H,
    ID_VALUES_READOUT,
    ID_VALUES_SLIDER_V,
    ID_VALUES_PROGRESS_V,
    ID_VALUES_DRAG_SPEED,
    ID_VALUES_DRAG_BIAS,
    ID_VALUES_DIAL,

    ID_WIN_LISTS = 2200,
    ID_LISTS_LISTBOX,
    ID_LISTS_COMBO,
    ID_LISTS_TREE,
    ID_LISTS_SCROLLBAR,

    ID_WIN_TABS = 2300,
    ID_TABS_CONTROL,
    ID_TABS_TAB0,
    ID_TABS_TAB1,
    ID_TABS_TAB2,
    ID_TABS_EDIT_NAME,
    ID_TABS_EDIT_PASSWORD,
    ID_TABS_BTN_APPLY,
    ID_TABS_LABEL_NAME,
    ID_TABS_LABEL_PASSWORD,
    ID_TABS_OPTION_0,
    ID_TABS_OPTION_1,
    ID_TABS_OPTION_2,
    ID_TABS_OPTION_SWITCH,
    ID_TABS_LOG,

    ID_WIN_PROPS = 2400,
    ID_PROPS_GRID,

    ID_WIN_ANIM = 2500,
    ID_ANIM_TIMELINE,
    ID_ANIM_STOPWATCH,
    ID_ANIM_BTN_START,
    ID_ANIM_BTN_STOP,
    ID_ANIM_BTN_RESET,
    ID_ANIM_COUNTDOWN,
    ID_ANIM_BTN_COUNTDOWN,

    ID_WIN_VECTORS = 2600,
    ID_VECTORS_LABEL3,
    ID_VECTORS_FIELD3,
    ID_VECTORS_LABEL4,
    ID_VECTORS_FIELD4,
    ID_VECTORS_LABEL_COLOR,
    ID_VECTORS_COLOR_A,
    ID_VECTORS_COLOR_B,
    ID_VECTORS_HINT,

    ID_WIN_PANELS = 2700,
    ID_PANELS_PANEL,
    ID_PANELS_BTN_0,
    ID_PANELS_BTN_1,
    ID_PANELS_BTN_2,
    ID_PANELS_HINT,
    ID_PANELS_GROUP_A,
    ID_PANELS_RADIO_A0,
    ID_PANELS_RADIO_A1,
    ID_PANELS_GROUP_B,
    ID_PANELS_CHECK_B0,
    ID_PANELS_CHECK_B1,

    // uma so id para o botao "Toast" das janelas criadas em runtime - a accao
    // e sempre a mesma, nao vale a pena multiplicar ids.
    ID_DYN_BTN_TOAST = 3000,
    ID_DYN_SLIDER,

    ID_DIALOG_ABOUT = 3100,
    ID_DIALOG_FILE,

    // janelas criadas em runtime ("File > New window")
    ID_DYN_BASE = 4000,
};

int dynamicWindowId(int n) { return ID_DYN_BASE + n * 10; }

// -- Estado do demo ----------------------------------------------------------
struct Demo
{
    Environment* gui = nullptr;

    // Janelas fixas do demo, pela ordem de buildWindows().
    Window* windows[8] = {};

    // Janelas criadas em runtime pelo menu File.
    std::vector<Window*> dynamicWindows;
    int nextDynamicWindow = 1;

    // Widgets que o demo le a cada frame para escrever os readouts.
    Slider* speedSlider = nullptr;
    ProgressBar* speedBar = nullptr;
    Slider* volumeSliderV = nullptr;
    ProgressBar* volumeBarV = nullptr;
    DragFloat* dragSpeed = nullptr;
    DragFloat* dragBias = nullptr;
    CircularDial* dial = nullptr;
    StaticText* valuesReadout = nullptr;

    CheckBox* checkWireframe = nullptr;
    Switch* basicSwitch = nullptr;
    Button* pushButton = nullptr;
    StaticText* basicReadout = nullptr;

    Timer* stopwatch = nullptr;
    Timer* countdown = nullptr;

    StatusBar* statusBar = nullptr;
    StaticText* statusLeft = nullptr;
    StaticText* statusRight = nullptr;

    SidePanel* sidePanel = nullptr;
    BottomPanel* outputPanel = nullptr;
    Switch* sideSwitch = nullptr;
    StaticText* sideSwitchReadout = nullptr;
    ListBox* outputLog = nullptr;

    MessageBox* aboutBox = nullptr;
    FileOpenDialog* fileDialog = nullptr;

    bool running = true;
};

// Acrescenta uma linha ao log do bottom panel, mantendo-o limitado - e um
// demo, nao vale a pena deixar crescer sem fim enquanto se clica.
void logLine(Demo& demo, const std::string& text)
{
    if (!demo.outputLog)
        return;
    if (demo.outputLog->getItemCount() > 200)
        demo.outputLog->clear();

    const int index = demo.outputLog->addItem(text);
    demo.outputLog->setSelected(index);
}

void toast(Demo& demo, const std::string& text, ToastSeverity severity)
{
    demo.gui->showToast(text, severity);
    logLine(demo, text);
}

// O MessageBox e modal por construcao e fecha-se a ele proprio (faz close(),
// que o esconde mas nao o apaga), por isso ha que voltar a montar o overlay
// modal antes de o reabrir: setModal(false) destroi o overlay antigo,
// setModal(true) cria um novo e traz a caixa para a frente.
void showAboutBox(Demo& demo)
{
    if (!demo.aboutBox)
        return;
    demo.aboutBox->setModal(false);
    demo.aboutBox->setVisible(true);
    demo.aboutBox->setModal(true);
    logLine(demo, "Abriu a caixa 'About'");
}

void showFileDialog(Demo& demo)
{
    if (!demo.fileDialog)
        return;
    demo.fileDialog->setVisible(true);
    demo.gui->setFocus(demo.fileDialog);
    logLine(demo, "Abriu o FileOpenDialog");
}

void createDynamicWindow(Demo& demo)
{
    const IntRect ws = demo.gui->getWorkspaceRect();
    const int n = demo.nextDynamicWindow++;

    // Cascata a partir do canto do workspace, a dar a volta ao fim de um
    // pouco para nao sairem todos exactamente uns em cima dos outros.
    const int offset = (n % 8) * 26;
    const IntRect rect(ws.x + 30 + offset, ws.y + 30 + offset, 340, 220);

    const std::string title = "New window " + std::to_string(n);
    Window* window = demo.gui->addWindow(title, rect, nullptr, dynamicWindowId(n));
    if (!window)
        return;

    const int top = window->getTitleBarHeight() + 8;
    demo.gui->addStaticText("Criada em runtime pelo menu File",
                            IntRect(10, top, 310, 18), window, dynamicWindowId(n) + 1);
    demo.gui->addEditBox(IntRect(10, top + 24, 310, 24), window,
                         dynamicWindowId(n) + 2, "escreve aqui");
    demo.gui->addCheckBox(IntRect(10, top + 56, 300, 20), window,
                          dynamicWindowId(n) + 3, "CheckBox da janela nova");
    demo.gui->addButton(IntRect(10, top + 82, 140, 26), window, ID_DYN_BTN_TOAST, "Mostrar toast");
    demo.gui->addSlider(IntRect(10, top + 116, 310, 20), true, window, ID_DYN_SLIDER);
    demo.gui->addProgressBar(IntRect(10, top + 142, 310, 20), true, window,
                             dynamicWindowId(n) + 4)->setRange(0.0f, 1.0f);

    demo.dynamicWindows.push_back(window);
    toast(demo, title + " criada", ToastSeverity::Success);
}

void runCommand(Demo& demo, int command)
{
    switch (command)
    {
        case CMD_NEW_WINDOW:
            createDynamicWindow(demo);
            break;

        case CMD_OPEN_FILE:
            showFileDialog(demo);
            break;

        case CMD_EXIT:
            demo.running = false;
            break;

        case CMD_TILE_WINDOWS:
            demo.gui->tileWindows();
            logLine(demo, "tileWindows()");
            break;

        case CMD_MINIMIZE_ALL:
            demo.gui->minimizeAllWindows();
            logLine(demo, "minimizeAllWindows()");
            break;

        case CMD_MAXIMIZE_ALL:
            demo.gui->maximizeAllWindows();
            logLine(demo, "maximizeAllWindows()");
            break;

        case CMD_SHOW_ALL_WINDOWS:
            for (int i = 0; i < 8; ++i)
                if (demo.windows[i])
                    demo.windows[i]->setVisible(true);
            for (size_t i = 0; i < demo.dynamicWindows.size(); ++i)
                demo.dynamicWindows[i]->setVisible(true);
            logLine(demo, "Todas as janelas visiveis");
            break;

        case CMD_HIDE_ALL_WINDOWS:
            // Esconde, nao apaga: os ponteiros que o demo guarda continuam
            // validos e "Show all windows" volta a mostrar tudo.
            for (int i = 0; i < 8; ++i)
                if (demo.windows[i])
                    demo.windows[i]->setVisible(false);
            for (size_t i = 0; i < demo.dynamicWindows.size(); ++i)
                demo.dynamicWindows[i]->setVisible(false);
            logLine(demo, "Todas as janelas escondidas");
            break;

        case CMD_TOGGLE_SIDE_PANEL:
            if (demo.sidePanel)
                demo.sidePanel->setVisible(!demo.sidePanel->isVisible());
            break;

        case CMD_TOGGLE_OUTPUT_PANEL:
            if (demo.outputPanel)
                demo.outputPanel->setVisible(!demo.outputPanel->isVisible());
            break;

        case CMD_TOAST:
            toast(demo, "Toast de exemplo", ToastSeverity::Warning);
            break;

        case CMD_ABOUT:
            showAboutBox(demo);
            break;

        default:
            break;
    }
}

// -- Receptor de eventos do GUI ----------------------------------------------
// Um EventReceiver (e nao gui.on(id, ...)) porque este e o caminho que o
// Environment usa para tudo o que suba pela arvore ate a raiz - botoes da
// toolbar, itens de menu, DialogResult - e e um ponteiro unico, definido uma
// vez.
class DemoReceiver : public EventReceiver
{
public:
    explicit DemoReceiver(Demo& demo) : mDemo(demo) {}

    bool onEvent(const Event& event) override
    {
        switch (event.type)
        {
            case EventType::ButtonClicked:
                return onButtonClicked(event.caller);

            case EventType::MenuItemSelected:
                return onMenuItemSelected(event.caller);

            case EventType::WindowClosed:
                if (event.caller)
                    logLine(mDemo, "Fechou '" + event.caller->getText() + "'");
                return true;

            case EventType::DialogResult:
                logLine(mDemo, std::string("MessageBox: ") + buttonName(event.mouseButton));
                return true;

            case EventType::FileSelected:
            {
                FileOpenDialog* dialog = static_cast<FileOpenDialog*>(event.caller);
                if (dialog)
                    toast(mDemo, "Ficheiro escolhido: " + dialog->getFileName(), ToastSeverity::Info);
                return true;
            }

            case EventType::DirectorySelected:
            {
                FileOpenDialog* dialog = static_cast<FileOpenDialog*>(event.caller);
                if (dialog)
                    toast(mDemo, "Pasta escolhida: " + dialog->getDirectoryName(), ToastSeverity::Info);
                return true;
            }

            case EventType::FileDialogCancelled:
                logLine(mDemo, "FileOpenDialog cancelado");
                return true;

            case EventType::TimerFinished:
                toast(mDemo, "Timer chegou ao fim", ToastSeverity::Warning);
                return true;

            default:
                return false;
        }
    }

private:
    static const char* buttonName(int which)
    {
        if (which == static_cast<int>(MessageBoxButtons::Ok)) return "OK";
        if (which == static_cast<int>(MessageBoxButtons::Cancel)) return "Cancel";
        if (which == static_cast<int>(MessageBoxButtons::Yes)) return "Yes";
        if (which == static_cast<int>(MessageBoxButtons::No)) return "No";
        return "fechado";
    }

    bool onButtonClicked(Element* caller)
    {
        if (!caller)
            return false;

        switch (caller->getId())
        {
            case ID_TOOL_TILE:
                runCommand(mDemo, CMD_TILE_WINDOWS);
                return true;
            case ID_TOOL_MINIMIZE:
                runCommand(mDemo, CMD_MINIMIZE_ALL);
                return true;
            case ID_TOOL_MAXIMIZE:
                runCommand(mDemo, CMD_MAXIMIZE_ALL);
                return true;
            case ID_TOOL_MSGBOX:
            case ID_SIDE_BTN_MSGBOX:
                runCommand(mDemo, CMD_ABOUT);
                return true;
            case ID_TOOL_FILE:
            case ID_SIDE_BTN_FILE:
                runCommand(mDemo, CMD_OPEN_FILE);
                return true;
            case ID_TOOL_TOAST:
            case ID_SIDE_BTN_TOAST:
            case ID_DYN_BTN_TOAST:
                runCommand(mDemo, CMD_TOAST);
                return true;
            case ID_TOOL_SIDE_PANEL:
                runCommand(mDemo, CMD_TOGGLE_SIDE_PANEL);
                return true;

            case ID_BASIC_BTN_CLICK:
                toast(mDemo, "Button 'Click me' clicado", ToastSeverity::Success);
                return true;

            case ID_ANIM_BTN_START:
                if (mDemo.stopwatch)
                    mDemo.stopwatch->start();
                logLine(mDemo, "Stopwatch: start");
                return true;
            case ID_ANIM_BTN_STOP:
                if (mDemo.stopwatch)
                    mDemo.stopwatch->stop();
                logLine(mDemo, "Stopwatch: stop");
                return true;
            case ID_ANIM_BTN_RESET:
                if (mDemo.stopwatch)
                    mDemo.stopwatch->reset();
                logLine(mDemo, "Stopwatch: reset");
                return true;
            case ID_ANIM_BTN_COUNTDOWN:
                if (mDemo.countdown)
                {
                    mDemo.countdown->reset();
                    mDemo.countdown->start();
                }
                logLine(mDemo, "Countdown: start");
                return true;

            default:
                return false;
        }
    }

    bool onMenuItemSelected(Element* caller)
    {
        ContextMenu* menu = static_cast<ContextMenu*>(caller);
        if (!menu)
            return false;

        const int index = menu->getSelectedItem();
        if (index < 0)
            return false;

        const int command = menu->getItemCommandId(index);
        if (command <= 0)
            return false;

        // Os itens de toggle do menu View ja foram invertidos pelo proprio
        // ContextMenu antes deste evento sair - aqui so ha que agir.
        runCommand(mDemo, command);
        return true;
    }

    Demo& mDemo;
};

// -- Construcao da interface -------------------------------------------------

// Celula (col, row) de uma grelha com margens iguais dentro de 'area'.
IntRect gridCell(const IntRect& area, int col, int row, int cols, int rows, int gap)
{
    const int cellW = (area.width - gap * (cols + 1)) / cols;
    const int cellH = (area.height - gap * (rows + 1)) / rows;
    return IntRect(area.x + gap + col * (cellW + gap),
                   area.y + gap + row * (cellH + gap),
                   cellW, cellH);
}

void buildMenuBar(Demo& demo)
{
    Menu* bar = demo.gui->addMenu(nullptr, ID_MENU_BAR);
    if (!bar)
        return;

    // Um submenu e um ContextMenu normal; e criado orfao (parent nullptr) e
    // sem roubar o foco, e o setSubMenu() adopta-o como filho do item da
    // barra - e ai as posicoes relativas que o Menu calcula passam a fazer
    // sentido (o submenu abre por baixo do item, na horizontal).
    struct MenuSpec
    {
        const char* title;
        ContextMenu* menu;
    };

    ContextMenu* fileMenu = new ContextMenu(demo.gui, nullptr, ID_MENU_FILE, IntRect(0, 0, 190, 10), false);
    fileMenu->setVisible(false);
    fileMenu->addItem("New window", CMD_NEW_WINDOW);
    fileMenu->addItem("Open file...", CMD_OPEN_FILE);
    fileMenu->addSeparator();
    fileMenu->addItem("Exit", CMD_EXIT);

    ContextMenu* windowsMenu = new ContextMenu(demo.gui, nullptr, ID_MENU_WINDOWS, IntRect(0, 0, 190, 10), false);
    windowsMenu->setVisible(false);
    windowsMenu->addItem("Tile windows", CMD_TILE_WINDOWS);
    windowsMenu->addItem("Minimize all", CMD_MINIMIZE_ALL);
    windowsMenu->addItem("Maximize all", CMD_MAXIMIZE_ALL);
    windowsMenu->addSeparator();
    windowsMenu->addItem("Show all windows", CMD_SHOW_ALL_WINDOWS);
    windowsMenu->addItem("Hide all windows", CMD_HIDE_ALL_WINDOWS);

    ContextMenu* viewMenu = new ContextMenu(demo.gui, nullptr, ID_MENU_VIEW, IntRect(0, 0, 190, 10), false);
    viewMenu->setVisible(false);
    viewMenu->addItem("Side panel", CMD_TOGGLE_SIDE_PANEL, true, false, true, true);
    viewMenu->addItem("Output panel", CMD_TOGGLE_OUTPUT_PANEL, true, false, true, true);
    viewMenu->addSeparator();
    viewMenu->addItem("Show a toast", CMD_TOAST);

    ContextMenu* helpMenu = new ContextMenu(demo.gui, nullptr, ID_MENU_HELP, IntRect(0, 0, 190, 10), false);
    helpMenu->setVisible(false);
    helpMenu->addItem("About...", CMD_ABOUT);

    const MenuSpec specs[] = {
        {"File", fileMenu},
        {"Windows", windowsMenu},
        {"View", viewMenu},
        {"Help", helpMenu},
    };

    const int count = static_cast<int>(sizeof(specs) / sizeof(specs[0]));
    for (int i = 0; i < count; ++i)
    {
        const int index = bar->addItem(specs[i].title, -1, true, /*hasSubMenu=*/true);
        bar->setSubMenu(index, specs[i].menu);
    }
}

void buildToolbar(Demo& demo)
{
    Toolbar* toolbar = demo.gui->addToolbar(nullptr, ID_TOOLBAR);
    if (!toolbar)
        return;

    toolbar->addButton(ID_TOOL_TILE, "Tile");
    toolbar->addButton(ID_TOOL_MINIMIZE, "Minimize all");
    toolbar->addButton(ID_TOOL_MAXIMIZE, "Maximize all");
    toolbar->addSeparator();
    toolbar->addButton(ID_TOOL_MSGBOX, "Message box");
    toolbar->addButton(ID_TOOL_FILE, "Open file...");
    toolbar->addButton(ID_TOOL_TOAST, "Toast");
    toolbar->addSeparator();
    toolbar->addButton(ID_TOOL_SIDE_PANEL, "Side panel", true);
}

void buildStatusBar(Demo& demo)
{
    demo.statusBar = demo.gui->addStatusBar(24, nullptr, ID_STATUS_BAR);
    if (!demo.statusBar)
        return;

    Element* content = demo.statusBar->getContentArea();
    if (!content)
        return;

    demo.statusLeft = demo.gui->addStaticText("", IntRect(0, 2, 700, 20), content, ID_STATUS_LEFT);
    demo.statusRight = demo.gui->addStaticText("", IntRect(700, 2, 700, 20), content, ID_STATUS_RIGHT);
    demo.statusRight->setTextAlign(TextAlign::Right);
}

void buildSidePanel(Demo& demo)
{
    demo.sidePanel = demo.gui->addSidePanel(DockSide::Left, 230, nullptr, ID_SIDE_PANEL,
                                            "Controls", SidePanelMode::Collapsible);
    if (!demo.sidePanel)
        return;

    Element* content = demo.sidePanel->getContentArea();
    if (!content)
        return;

    const int width = 200;

    demo.gui->addStaticText("Widgets do chrome", IntRect(0, 0, width, 18), content, ID_SIDE_TITLE);

    demo.sideSwitch = demo.gui->addSwitch(IntRect(0, 0, width, 24), content, ID_SIDE_SWITCH);
    demo.sideSwitch->setChecked(true);
    demo.sideSwitchReadout = demo.gui->addStaticText("VSync: on", IntRect(0, 0, width, 18),
                                                     content, ID_SIDE_SWITCH_READOUT);

    demo.gui->addStaticText("Opacidade do painel", IntRect(0, 0, width, 18),
                            content, ID_SIDE_SLIDER_LABEL);
    Slider* slider = demo.gui->addSlider(IntRect(0, 0, width, 20), true, content, ID_SIDE_SLIDER);
    slider->setRange(0.0f, 1.0f);
    slider->setValue(0.75f);

    ComboBox* combo = demo.gui->addComboBox(IntRect(0, 0, width, 24), content, ID_SIDE_COMBO);
    combo->addItem("1080p");
    combo->addItem("1440p");
    combo->addItem("4K");
    combo->setSelected(1);

    demo.gui->addEditBox(IntRect(0, 0, width, 24), content, ID_SIDE_EDIT, "EditBox do chrome");

    demo.gui->addCheckBox(IntRect(0, 0, width, 20), content, ID_SIDE_CHECK, "Auto-refresh");

    demo.gui->addButton(IntRect(0, 0, width, 28), content, ID_SIDE_BTN_MSGBOX, "Message box");
    demo.gui->addButton(IntRect(0, 0, width, 28), content, ID_SIDE_BTN_FILE, "Open file...");
    demo.gui->addButton(IntRect(0, 0, width, 28), content, ID_SIDE_BTN_TOAST, "Toast");

    // O layout automatico do SidePanel posiciona os filhos em coluna, um por
    // linha, esticados a largura toda - chamado uma vez, no fim.
    demo.sidePanel->stackContentVertically();
}

void buildOutputPanel(Demo& demo)
{
    demo.outputPanel = demo.gui->addBottomPanel(110, nullptr, ID_OUTPUT_PANEL, "Output");
    if (!demo.outputPanel)
        return;

    Element* content = demo.outputPanel->getContentArea();
    if (!content)
        return;

    demo.outputLog = demo.gui->addListBox(IntRect(0, 0, 400, 60), content, ID_OUTPUT_LOG);
    demo.outputPanel->stackContentHorizontally();

    logLine(demo, "GuiDemo arrancou - clica em qualquer coisa para ver aqui o registo");
}

Window* buildBasicWindow(Demo& demo, const IntRect& rect)
{
    Window* window = demo.gui->addWindow("Basic widgets", rect, nullptr, ID_WIN_BASIC);
    if (!window)
        return nullptr;

    const int t = window->getTitleBarHeight() + 6;

    demo.gui->addButton(IntRect(10, t, 120, 26), window, ID_BASIC_BTN_CLICK, "Click me");
    demo.pushButton = demo.gui->addButton(IntRect(140, t, 140, 26), window,
                                          ID_BASIC_BTN_PUSH, "Push (toggle)");
    demo.pushButton->setPushButton(true);

    demo.checkWireframe = demo.gui->addCheckBox(IntRect(10, t + 34, 130, 20), window,
                                                ID_BASIC_CHECK_0, "Wireframe");
    demo.gui->addCheckBox(IntRect(145, t + 34, 130, 20), window, ID_BASIC_CHECK_1, "Bounds");
    demo.gui->addCheckBox(IntRect(280, t + 34, 120, 20), window, ID_BASIC_CHECK_2, "Ligado");

    demo.gui->addStaticText("Radios (exclusivos entre si)",
                            IntRect(10, t + 60, 300, 18), window, ID_BASIC_RADIO_LABEL);
    RadioButton* radio0 = demo.gui->addRadioButton(IntRect(10, t + 80, 120, 20), window,
                                                  ID_BASIC_RADIO_0, "Forward");
    demo.gui->addRadioButton(IntRect(140, t + 80, 120, 20), window, ID_BASIC_RADIO_1, "Deferred");
    demo.gui->addRadioButton(IntRect(270, t + 80, 130, 20), window, ID_BASIC_RADIO_2, "Unlit");
    radio0->setChecked(true);

    demo.basicSwitch = demo.gui->addSwitch(IntRect(10, t + 108, 60, 24), window, ID_BASIC_SWITCH);
    demo.basicSwitch->setChecked(true);
    demo.basicReadout = demo.gui->addStaticText("", IntRect(80, t + 112, 320, 18),
                                               window, ID_BASIC_READOUT);

    GroupBox* group = demo.gui->addGroupBox(IntRect(10, t + 140, 390, 84), window,
                                           ID_BASIC_GROUP, "GroupBox");
    demo.gui->addCheckBox(IntRect(10, group->getContentTop(), 180, 20), group,
                          ID_BASIC_GROUP_CHECK_0, "Dentro do GroupBox");
    demo.gui->addCheckBox(IntRect(10, group->getContentTop() + 22, 180, 20), group,
                          ID_BASIC_GROUP_CHECK_1, "Outra opcao");

    return window;
}

Window* buildValuesWindow(Demo& demo, const IntRect& rect)
{
    Window* window = demo.gui->addWindow("Values & dials", rect, nullptr, ID_WIN_VALUES);
    if (!window)
        return nullptr;

    const int t = window->getTitleBarHeight() + 6;

    demo.gui->addStaticText("Speed - o slider conduz a barra",
                            IntRect(10, t, 300, 18), window, ID_VALUES_LABEL);

    demo.speedSlider = demo.gui->addSlider(IntRect(10, t + 20, 240, 20), true,
                                           window, ID_VALUES_SLIDER_H);
    demo.speedSlider->setRange(0.0f, 1.0f);
    demo.speedSlider->setValue(0.35f);

    demo.speedBar = demo.gui->addProgressBar(IntRect(10, t + 44, 240, 20), true,
                                            window, ID_VALUES_PROGRESS_H);
    demo.speedBar->setRange(0.0f, 1.0f);

    demo.valuesReadout = demo.gui->addStaticText("", IntRect(10, t + 68, 380, 18),
                                                window, ID_VALUES_READOUT);

    demo.volumeSliderV = demo.gui->addSlider(IntRect(10, t + 90, 22, 130), false,
                                            window, ID_VALUES_SLIDER_V);
    demo.volumeSliderV->setRange(0.0f, 1.0f);
    demo.volumeSliderV->setValue(0.6f);

    demo.volumeBarV = demo.gui->addProgressBar(IntRect(40, t + 90, 22, 130), false,
                                              window, ID_VALUES_PROGRESS_V);
    demo.volumeBarV->setRange(0.0f, 1.0f);

    demo.dragSpeed = demo.gui->addDragFloat(IntRect(74, t + 90, 160, 24), window,
                                            ID_VALUES_DRAG_SPEED);
    demo.dragSpeed->setRange(0.0f, 100.0f);
    demo.dragSpeed->setValue(25.0f);

    demo.dragBias = demo.gui->addDragFloat(IntRect(74, t + 120, 160, 24), window,
                                           ID_VALUES_DRAG_BIAS);
    demo.dragBias->setRange(-1.0f, 1.0f);
    demo.dragBias->setValue(0.15f);
    demo.dragBias->setDecimals(3);

    demo.dial = demo.gui->addCircularDial(IntRect(252, t + 90, 130, 130), window, ID_VALUES_DIAL);
    demo.dial->setRange(0.0f, 360.0f);
    demo.dial->setValue(135.0f);
    demo.dial->setStep(5.0f);

    return window;
}

Window* buildListsWindow(Demo& demo, const IntRect& rect)
{
    Window* window = demo.gui->addWindow("Lists", rect, nullptr, ID_WIN_LISTS);
    if (!window)
        return nullptr;

    const int t = window->getTitleBarHeight() + 6;

    ListBox* list = demo.gui->addListBox(IntRect(10, t, 180, 184), window, ID_LISTS_LISTBOX);
    for (int i = 1; i <= 14; ++i)
    {
        char line[64];
        std::snprintf(line, sizeof(line), "Item %d da lista", i);
        list->addItem(line);
    }
    list->setSelected(3);

    ComboBox* combo = demo.gui->addComboBox(IntRect(10, t + 192, 180, 24), window, ID_LISTS_COMBO);
    combo->addItem("Forward");
    combo->addItem("Deferred");
    combo->addItem("Unlit");

    TreeView* tree = demo.gui->addTreeView(IntRect(200, t, 200, 184), window, ID_LISTS_TREE);
    const int scene = tree->addItem("Scene");
    const int lights = tree->addItem("Lights", scene);
    tree->addItem("Sun", lights);
    tree->addItem("Fill", lights);
    const int objects = tree->addItem("Objects", scene);
    tree->addItem("Sponza", objects);
    tree->addItem("Floor", objects);
    tree->addItem("Sky", objects);
    tree->setExpanded(scene, true);
    tree->setExpanded(lights, true);

    ScrollBar* bar = demo.gui->addScrollBar(IntRect(200, t + 192, 200, 16), true,
                                           window, ID_LISTS_SCROLLBAR);
    bar->setRange(0, 100);
    bar->setPos(30);

    return window;
}

Window* buildTabsWindow(Demo& demo, const IntRect& rect)
{
    Window* window = demo.gui->addWindow("Tabs & text", rect, nullptr, ID_WIN_TABS);
    if (!window)
        return nullptr;

    const int t = window->getTitleBarHeight() + 6;
    TabControl* tabs = demo.gui->addTabControl(IntRect(10, t, 390, 212), window, ID_TABS_CONTROL);
    if (!tabs)
        return window;

    Tab* general = tabs->addTab("Geral", ID_TABS_TAB0);
    if (general)
    {
        demo.gui->addStaticText("Nome:", IntRect(10, 12, 60, 18), general, ID_TABS_LABEL_NAME);
        demo.gui->addEditBox(IntRect(70, 10, 260, 24), general, ID_TABS_EDIT_NAME, "Aurora3D");
        demo.gui->addStaticText("Password:", IntRect(10, 44, 60, 18), general, ID_TABS_LABEL_PASSWORD);
        EditBox* password = demo.gui->addEditBox(IntRect(70, 42, 260, 24), general,
                                                ID_TABS_EDIT_PASSWORD);
        password->setPasswordBox(true);
        demo.gui->addButton(IntRect(70, 74, 130, 28), general, ID_TABS_BTN_APPLY, "Apply");
    }

    Tab* options = tabs->addTab("Opcoes", ID_TABS_TAB1);
    if (options)
    {
        demo.gui->addCheckBox(IntRect(10, 12, 240, 20), options, ID_TABS_OPTION_0, "Activar sombras");
        demo.gui->addCheckBox(IntRect(10, 36, 240, 20), options, ID_TABS_OPTION_1, "Activar IBL");
        demo.gui->addCheckBox(IntRect(10, 60, 240, 20), options, ID_TABS_OPTION_2, "Debug de normais");
        demo.gui->addSwitch(IntRect(10, 88, 60, 24), options, ID_TABS_OPTION_SWITCH);
    }

    Tab* log = tabs->addTab("Log", ID_TABS_TAB2, /*closable=*/true);
    if (log)
    {
        ListBox* box = demo.gui->addListBox(IntRect(10, 10, 360, 150), log, ID_TABS_LOG);
        for (int i = 0; i < 18; ++i)
        {
            char line[64];
            std::snprintf(line, sizeof(line), "linha de log %02d", i);
            box->addItem(line);
        }
    }

    return window;
}

Window* buildPropertiesWindow(Demo& demo, const IntRect& rect)
{
    Window* window = demo.gui->addWindow("Properties", rect, nullptr, ID_WIN_PROPS);
    if (!window)
        return nullptr;

    const int t = window->getTitleBarHeight() + 6;
    PropertyGrid* grid = demo.gui->addPropertyGrid(IntRect(10, t, 390, 212), window, ID_PROPS_GRID);
    if (!grid)
        return window;

    grid->setLabelWidth(120);
    grid->addString("Name", "Sponza");
    grid->addBool("Active", true);
    grid->addFloatRange("Health", 100.0f, 0.0f, 100.0f);
    grid->addInt("Cascatas", 4);
    grid->addVec3("Position", Vec3(1100.0f, 180.0f, -45.0f));
    grid->addEnum("Team", {"Red", "Blue", "Neutral"}, 1);
    grid->addColor("Tint", Color(255, 140, 40, 255));

    return window;
}

Window* buildAnimationWindow(Demo& demo, const IntRect& rect)
{
    Window* window = demo.gui->addWindow("Animation", rect, nullptr, ID_WIN_ANIM);
    if (!window)
        return nullptr;

    const int t = window->getTitleBarHeight() + 6;

    Timeline* timeline = demo.gui->addTimeline(IntRect(10, t, 390, 112), window, ID_ANIM_TIMELINE);
    if (timeline)
    {
        timeline->setDuration(5.0f);
        timeline->setTime(1.4f);

        // A referencia devolvida pelo addTrack() pode ser invalidada quando se
        // acrescentam mais tracks (o vector realoca), por isso as keyframes de
        // cada uma sao postas logo a seguir a cria-la.
        Timeline::Track& position = timeline->addTrack("Position");
        position.addKeyframe(0.0f);
        position.addKeyframe(1.5f);
        position.addKeyframe(3.0f);

        Timeline::Track& rotation = timeline->addTrack("Rotation");
        rotation.addKeyframe(0.0f);
        rotation.addKeyframe(2.5f);
        rotation.addKeyframe(4.0f);

        Timeline::Track& scale = timeline->addTrack("Scale");
        scale.addKeyframe(0.5f);
        scale.addKeyframe(4.5f);
    }

    demo.stopwatch = demo.gui->addTimer(IntRect(10, t + 120, 170, 30), window, ID_ANIM_STOPWATCH);
    demo.stopwatch->setMode(TimerMode::Stopwatch);
    demo.stopwatch->setDuration(60.0f);
    demo.stopwatch->showMilliseconds(true);

    demo.gui->addButton(IntRect(10, t + 156, 52, 26), window, ID_ANIM_BTN_START, "Start");
    demo.gui->addButton(IntRect(66, t + 156, 52, 26), window, ID_ANIM_BTN_STOP, "Stop");
    demo.gui->addButton(IntRect(122, t + 156, 58, 26), window, ID_ANIM_BTN_RESET, "Reset");

    demo.countdown = demo.gui->addTimer(IntRect(200, t + 120, 170, 30), window, ID_ANIM_COUNTDOWN);
    demo.countdown->setMode(TimerMode::Countdown);
    demo.countdown->setDuration(10.0f);
    demo.countdown->showMilliseconds(false);
    demo.gui->addButton(IntRect(200, t + 156, 90, 26), window, ID_ANIM_BTN_COUNTDOWN, "Start 10s");

    return window;
}

Window* buildVectorsWindow(Demo& demo, const IntRect& rect)
{
    Window* window = demo.gui->addWindow("Vectors & colour", rect, nullptr, ID_WIN_VECTORS);
    if (!window)
        return nullptr;

    const int t = window->getTitleBarHeight() + 6;

    demo.gui->addStaticText("VectorField (3 componentes)", IntRect(10, t, 300, 18),
                            window, ID_VECTORS_LABEL3);
    VectorField* field3 = demo.gui->addVectorField(IntRect(10, t + 20, 390, 24), 3,
                                                  window, ID_VECTORS_FIELD3);
    field3->setVec3(Vec3(1.0f, 2.0f, 3.0f));

    demo.gui->addStaticText("VectorField (4 componentes)", IntRect(10, t + 50, 300, 18),
                            window, ID_VECTORS_LABEL4);
    VectorField* field4 = demo.gui->addVectorField(IntRect(10, t + 70, 390, 24), 4,
                                                  window, ID_VECTORS_FIELD4);
    field4->setVec4(Vec4(1.0f, 1.0f, 1.0f, 1.0f));

    demo.gui->addStaticText("ColorField (com e sem alpha)", IntRect(10, t + 100, 300, 18),
                            window, ID_VECTORS_LABEL_COLOR);
    ColorField* colourA = demo.gui->addColorField(IntRect(10, t + 120, 180, 26), true,
                                                 window, ID_VECTORS_COLOR_A);
    colourA->setColor(Color(80, 160, 255, 200));

    ColorField* colourB = demo.gui->addColorField(IntRect(200, t + 120, 180, 26), false,
                                                 window, ID_VECTORS_COLOR_B);
    colourB->setColor(Color(255, 90, 60, 255));

    demo.gui->addStaticText("Clica num swatch para abrir o popup: roda do hue, "
                            "barra de valor e barra de alpha",
                            IntRect(10, t + 156, 390, 34), window, ID_VECTORS_HINT);

    return window;
}

Window* buildPanelsWindow(Demo& demo, const IntRect& rect)
{
    Window* window = demo.gui->addWindow("Panels & groups", rect, nullptr, ID_WIN_PANELS);
    if (!window)
        return nullptr;

    const int t = window->getTitleBarHeight() + 6;

    // Um Panel reaplica o seu Layout sempre que se acrescenta/remove um filho;
    // sem Layout os filhos ficam onde lhes dizemos - aqui usa-se o helper
    // stackVertically() para os por em coluna, um por linha, esticados.
    Panel* panel = demo.gui->addPanel(IntRect(10, t, 180, 212), window, ID_PANELS_PANEL);
    if (panel)
    {
        panel->setDrawBackground(true);
        demo.gui->addButton(IntRect(0, 0, 0, 30), panel, ID_PANELS_BTN_0, "Botao A");
        demo.gui->addButton(IntRect(0, 0, 0, 30), panel, ID_PANELS_BTN_1, "Botao B");
        demo.gui->addButton(IntRect(0, 0, 0, 30), panel, ID_PANELS_BTN_2, "Botao C");
        demo.gui->addStaticText("Empilhados pelo stackVertically()",
                                IntRect(0, 0, 0, 44), panel, ID_PANELS_HINT);
        stackVertically(panel, 8, 6);
    }

    GroupBox* groupA = demo.gui->addGroupBox(IntRect(200, t, 200, 102), window,
                                            ID_PANELS_GROUP_A, "Modo de sombra");
    demo.gui->addRadioButton(IntRect(10, groupA->getContentTop(), 170, 20), groupA,
                             ID_PANELS_RADIO_A0, "Simple");
    demo.gui->addRadioButton(IntRect(10, groupA->getContentTop() + 22, 170, 20), groupA,
                             ID_PANELS_RADIO_A1, "Focused");

    GroupBox* groupB = demo.gui->addGroupBox(IntRect(200, t + 110, 200, 102), window,
                                            ID_PANELS_GROUP_B, "Debug");
    demo.gui->addCheckBox(IntRect(10, groupB->getContentTop(), 170, 20), groupB,
                          ID_PANELS_CHECK_B0, "Mostrar cascatas");
    demo.gui->addCheckBox(IntRect(10, groupB->getContentTop() + 22, 170, 20), groupB,
                          ID_PANELS_CHECK_B1, "Mostrar normais");

    return window;
}

void buildChrome(Demo& demo)
{
    buildMenuBar(demo);
    buildToolbar(demo);
    buildSidePanel(demo);
    buildOutputPanel(demo);
    buildStatusBar(demo);

    demo.aboutBox = demo.gui->addMessageBox(
        "About GuiDemo",
        "GuiDemo e o banco de ensaio visual do Aurora::UI: abre varias janelas "
        "ao mesmo tempo para testar os widgets. Arrasta os titulos, redimensiona "
        "pelas esquinas, usa o menu Windows para arrumar tudo e o menu View para "
        "ligar e desligar os paineis.",
        MessageBoxButtons::Ok | MessageBoxButtons::Cancel,
        nullptr, ID_DIALOG_ABOUT);
    if (demo.aboutBox)
    {
        // O MessageBox nasce modal e visivel, com um overlay a cobrir o ecra
        // todo - o setModal(false) e que destroi esse overlay, e o
        // setVisible(false) esconde so a caixa (o close() dela so faz isto
        // aos dois, e nao pode ser usado antes de ela existir para o
        // utilizador).
        demo.aboutBox->setModal(false);
        demo.aboutBox->setVisible(false);
    }

    demo.fileDialog = demo.gui->addFileOpenDialog("Abrir ficheiro...", nullptr, ID_DIALOG_FILE);
    if (demo.fileDialog)
    {
        demo.fileDialog->setShowPreview(true);
        demo.fileDialog->setVisible(false);
    }
}

void buildWindows(Demo& demo)
{
    // O workspace so existe depois do chrome estar montado - e a area que
    // sobra depois do menu/toolbar/paineis/status bar.
    const IntRect ws = demo.gui->getWorkspaceRect();

    demo.windows[0] = buildBasicWindow(demo, gridCell(ws, 0, 0, 3, 3, 8));
    demo.windows[1] = buildValuesWindow(demo, gridCell(ws, 1, 0, 3, 3, 8));
    demo.windows[2] = buildListsWindow(demo, gridCell(ws, 2, 0, 3, 3, 8));
    demo.windows[3] = buildTabsWindow(demo, gridCell(ws, 0, 1, 3, 3, 8));
    demo.windows[4] = buildPropertiesWindow(demo, gridCell(ws, 1, 1, 3, 3, 8));
    demo.windows[5] = buildAnimationWindow(demo, gridCell(ws, 2, 1, 3, 3, 8));
    demo.windows[6] = buildVectorsWindow(demo, gridCell(ws, 0, 2, 3, 3, 8));
    demo.windows[7] = buildPanelsWindow(demo, gridCell(ws, 1, 2, 3, 3, 8));
}

void buildUi(Demo& demo)
{
    buildChrome(demo);
    buildWindows(demo);
}

const char* elementTypeName(ElementType type)
{
    switch (type)
    {
        case ElementType::Button: return "Button";
        case ElementType::StaticText: return "StaticText";
        case ElementType::CheckBox: return "CheckBox";
        case ElementType::RadioButton: return "RadioButton";
        case ElementType::GroupBox: return "GroupBox";
        case ElementType::Window: return "Window";
        case ElementType::ScrollBar: return "ScrollBar";
        case ElementType::Slider: return "Slider";
        case ElementType::ProgressBar: return "ProgressBar";
        case ElementType::Switch: return "Switch";
        case ElementType::DragFloat: return "DragFloat";
        case ElementType::VectorField: return "VectorField";
        case ElementType::ColorField: return "ColorField";
        case ElementType::ListBox: return "ListBox";
        case ElementType::TreeView: return "TreeView";
        case ElementType::PropertyGrid: return "PropertyGrid";
        case ElementType::ComboBox: return "ComboBox";
        case ElementType::TabControl: return "TabControl";
        case ElementType::Tab: return "Tab";
        case ElementType::EditBox: return "EditBox";
        case ElementType::FileOpenDialog: return "FileOpenDialog";
        case ElementType::FileListView: return "FileListView";
        case ElementType::Image: return "Image";
        case ElementType::Toolbar: return "Toolbar";
        case ElementType::Menu: return "Menu";
        case ElementType::ContextMenu: return "ContextMenu";
        case ElementType::Toast: return "Toast";
        case ElementType::SidePanel: return "SidePanel";
        case ElementType::MessageBox: return "MessageBox";
        case ElementType::Timeline: return "Timeline";
        case ElementType::StatusBar: return "StatusBar";
        case ElementType::Panel: return "Panel";
        case ElementType::BottomPanel: return "BottomPanel";
        case ElementType::EditorWorkspace: return "EditorWorkspace";
        case ElementType::Timer: return "Timer";
        case ElementType::CircularDial: return "CircularDial";
        default: return "Element";
    }
}

// Le os widgets a cada frame e escreve os readouts - a demonstracao de que o
// estado anda mesmo de um lado para o outro (o slider conduz a barra).
void updateReadouts(Demo& demo)
{
    char buffer[192];

    if (demo.speedSlider && demo.speedBar && demo.valuesReadout)
    {
        const float speed = demo.speedSlider->getValue();
        const float volume = demo.volumeSliderV ? demo.volumeSliderV->getValue() : 0.0f;
        demo.speedBar->setValue(speed);
        if (demo.volumeBarV)
            demo.volumeBarV->setValue(volume);

        std::snprintf(buffer, sizeof(buffer),
                      "speed %.2f   volume %.2f   dial %.0f\xC2\xB0   drag %.2f / %.3f",
                      speed, volume,
                      demo.dial ? demo.dial->getValue() : 0.0f,
                      demo.dragSpeed ? demo.dragSpeed->getValue() : 0.0f,
                      demo.dragBias ? demo.dragBias->getValue() : 0.0f);
        demo.valuesReadout->setText(buffer);
    }

    if (demo.basicReadout)
    {
        std::snprintf(buffer, sizeof(buffer), "Switch: %s   Push: %s   Wireframe: %s",
                      demo.basicSwitch && demo.basicSwitch->isChecked() ? "on" : "off",
                      demo.pushButton && demo.pushButton->isPressed() ? "pressionado" : "solto",
                      demo.checkWireframe && demo.checkWireframe->isChecked() ? "on" : "off");
        demo.basicReadout->setText(buffer);
    }

    if (demo.sideSwitchReadout && demo.sideSwitch)
        demo.sideSwitchReadout->setText(demo.sideSwitch->isChecked() ? "VSync: on" : "VSync: off");
}

int countVisibleWindows(Demo& demo)
{
    int count = 0;
    for (int i = 0; i < 8; ++i)
        if (demo.windows[i] && demo.windows[i]->isVisible())
            ++count;
    for (size_t i = 0; i < demo.dynamicWindows.size(); ++i)
        if (demo.dynamicWindows[i]->isVisible())
            ++count;
    return count;
}

void updateStatusBar(Demo& demo, int fps)
{
    if (!demo.statusBar || !demo.statusLeft || !demo.statusRight)
        return;

    // A StatusBar e uma barra cheia mas o seu content area tem largura fixa
    // (a que a barra tinha quando nasceu), por isso depois de um resize ha
    // que voltar a estica-lo - senao o texto da direita fica a meio caminho.
    const IntRect bar = demo.statusBar->getRelativeRect();
    Element* content = demo.statusBar->getContentArea();
    if (content)
        content->setRelativeRect(IntRect(6, 0, Max(0, bar.width - 12), bar.height));

    const int half = Max(0, bar.width - 12) / 2;
    demo.statusLeft->setRelativeRect(IntRect(0, 2, half, bar.height - 4));
    demo.statusRight->setRelativeRect(IntRect(half, 2, half, bar.height - 4));

    char buffer[192];
    const Element* root = demo.gui->getRoot();
    std::snprintf(buffer, sizeof(buffer), "FPS %d   janelas abertas %d   elementos no root %zu",
                  fps, countVisibleWindows(demo), root ? root->getChildren().size() : 0u);
    demo.statusLeft->setText(buffer);

    const IntRect workspace = demo.gui->getWorkspaceRect();
    Element* hovered = demo.gui->getHovered();
    std::snprintf(buffer, sizeof(buffer), "workspace %dx%d   hover: %s",
                  workspace.width, workspace.height,
                  hovered ? elementTypeName(hovered->getType()) : "-");
    demo.statusRight->setText(buffer);
}

SkinType skinFromArgument(int argc, char** argv)
{
    if (argc < 2 || !argv[1])
        return SkinType::Classic;

    const char* name = argv[1];
    if (name[0] == '-' && name[1] == '-')
        name += 2;

    if (std::strcmp(name, "dark") == 0)
        return SkinType::Dark;
    if (std::strcmp(name, "metallic") == 0)
        return SkinType::Metallic;
    if (std::strcmp(name, "burning") == 0)
        return SkinType::Burning;
    return SkinType::Classic;
}

} // namespace

int main(int argc, char** argv)
{
    const SkinType skin = skinFromArgument(argc, argv);

    Platform::Device device;
    if (!device.create("Aurora GuiDemo", 1500, 950))
    {
        Log::error("GuiDemo: nao consegui criar a janela");
        return 1;
    }

    BatchRenderer batch;
    if (!batch.Init())
    {
        Log::error("GuiDemo: BatchRenderer::Init falhou");
        device.destroy();
        return 1;
    }
    batch.Resize(device.getWidth(), device.getHeight());

    Environment gui(&batch, device.getWidth(), device.getHeight());
    if (!gui.init(skin))
    {
        Log::error("GuiDemo: Environment::init falhou");
        batch.Shutdown();
        device.destroy();
        return 1;
    }

    Demo demo;
    demo.gui = &gui;
    buildUi(demo);

    DemoReceiver receiver(demo);
    gui.setEventReceiver(&receiver);

    Log::info("GuiDemo: chrome + 8 janelas de widgets");

    int lastWidth = device.getWidth();
    int lastHeight = device.getHeight();

    while (device.isOpen() && demo.running)
    {
        device.update();
        if (device.isMinimized())
            continue;

        const float dt = device.getDeltaTime();
        const int width = device.getWidth();
        const int height = device.getHeight();
        if (height <= 0)
            continue;

        // O Environment e o BatchRenderer guardam o tamanho do ecra, por isso
        // um resize tem de lhes ser comunicado - senao os widgets desenham e
        // testam os cliques em coordenadas erradas.
        if (width != lastWidth || height != lastHeight)
        {
            lastWidth = width;
            lastHeight = height;
            batch.Resize(width, height);
            gui.setScreenSize(width, height);
        }

        gui.processEvents(dt);
        gui.update(dt);
        updateReadouts(demo);
        updateStatusBar(demo, device.getFPS());

        RenderSystem& renderSystem = device.getRenderSystem();
        renderSystem.resetFrameStats();
        renderSystem.setRenderTarget(nullptr);
        renderSystem.setViewport(0, 0, width, height);
        renderSystem.setClearColor(0.07f, 0.08f, 0.10f, 1.0f);
        renderSystem.clear();

        // A GUI desenha em pixels de ecra, por isso a matriz e a ortografica
        // com o eixo Y a descer - a mesma ordem do SponzaDemo.
        const Mat4 ortho = Mat4::Ortho(0.0f, static_cast<float>(width),
                                       static_cast<float>(height), 0.0f, -1.0f, 1.0f);
        batch.SetProjection(ortho);
        batch.SetDepthTest(false);
        batch.SetDepthWrite(false);
        batch.SetBlend(true);
        batch.SetBlendMode(BatchRenderer::BLEND_ALPHA);
        batch.SetCullFace(false);
        batch.SetColor(static_cast<unsigned char>(255), static_cast<unsigned char>(255),
                       static_cast<unsigned char>(255), static_cast<unsigned char>(255));
        batch.BeginFrame();
        gui.drawAll();
        batch.EndFrame();
        batch.DrawRenderBatch();

        device.flip();
    }

    gui.setEventReceiver(nullptr);
    gui.shutdown();
    batch.Shutdown();
    device.destroy();
    return 0;
}
