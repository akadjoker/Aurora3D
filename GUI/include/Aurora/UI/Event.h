#pragma once

namespace Aurora
{
namespace UI
{

class Element;

enum class EventType
{
    MousePressed,
    MouseReleased,
    MouseMoved,
    MouseWheel,
    KeyPressed,
    KeyReleased,
    Character,
    ElementFocused,
    ElementFocusLost,
    ElementHovered,
    ElementLeft,
    ButtonClicked,
    CheckBoxChanged,
    RadioChanged,
    WindowClosed,
    ScrollBarChanged,
    SliderChanged,
    SwitchChanged,
    DragFloatChanged,
    VectorFieldChanged,
    ColorFieldChanged,
    ListBoxChanged,
    ListBoxSelectedAgain,
    TreeItemMoved,
    PropertyChanged,
    ComboBoxChanged,
    TabChanged,
    TabClosed,
    EditBoxEnter,
    FileSelected,
    DirectorySelected,
    FileDialogCancelled,
    MenuItemSelected,
    MenuClosed,
    DialogResult,
    TimelineChanged,
    TimerFinished,
    CircularDialChanged
};

struct Event
{
    EventType type;
    Element* caller;
    Element* related;
    int mouseX;
    int mouseY;
    int mouseButton;
    int keyCode;
    int character;
    int mouseWheel;
    bool ctrl;

    Event()
        : type(EventType::MouseMoved)
        , caller(nullptr)
        , related(nullptr)
        , mouseX(0)
        , mouseY(0)
        , mouseButton(0)
        , keyCode(0)
        , character(0)
        , mouseWheel(0)
        , ctrl(false)
    {}
};

} // namespace UI
} // namespace Aurora
