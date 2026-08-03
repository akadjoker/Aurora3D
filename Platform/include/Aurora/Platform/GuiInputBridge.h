#pragma once

namespace Aurora
{
namespace UI
{
class Environment;
}

namespace Platform
{

// Feeds Aurora::Platform::Input's per-frame state into a UI::Environment:
// mouse move/press/release/wheel, character input, and key press with
// repeat. Call once per frame after Input::Update()/pollEvents(), instead
// of copy-pasting the mouse/keyboard glue into every GUI-using demo.
void FeedGuiInput(UI::Environment& gui, float dt);

} // namespace Platform
} // namespace Aurora
