#include "Aurora/Platform/GuiInputBridge.h"
#include "Aurora/Platform/Input.h"
#include "Aurora/UI/Environment.h"

namespace Aurora
{
namespace Platform
{

void FeedGuiInput(UI::Environment& gui, float dt)
{
    Vec2 mousePos = Input::GetMousePosition();
    gui.onMouseMove(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y));

    if (Input::IsMousePressed(LEFT))
        gui.onMousePressed(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y), 0);
    if (Input::IsMouseReleased(LEFT))
        gui.onMouseReleased(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y), 0);

    if (Input::IsMousePressed(RIGHT))
        gui.onMousePressed(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y), 1);
    if (Input::IsMouseReleased(RIGHT))
        gui.onMouseReleased(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y), 1);

    float wheel = Input::GetMouseWheelMoveV();
    if (wheel != 0.0f)
    {
        gui.onMouseWheel(static_cast<int>(mousePos.x), static_cast<int>(mousePos.y),
                          static_cast<int>(wheel));
    }

    // Text input (EditBox) - GetCharPressed() pops one queued UTF-8 byte at a
    // time, in original order, so multi-byte characters reassemble correctly
    // on the receiving EditBox.
    int ch;
    while ((ch = Input::GetCharPressed()) != 0)
        gui.onCharacter(ch);

    // Navigation/editing keys used by EditBox and ListBox. Holding a key
    // must keep firing onKeyPressed (standard text-field repeat), not just
    // once on the initial press-down transition.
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
}

} // namespace Platform
} // namespace Aurora
