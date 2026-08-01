#ifndef __Aurora_Scene_FreeFlyComponent_H__
#define __Aurora_Scene_FreeFlyComponent_H__

#include "Aurora/Scene/Component.h"
#include "Aurora/Platform/Input.h"

namespace Aurora
{
namespace Scene
{

// WASD-style free-fly movement + mouse-look. Polls Input itself every
// onUpdate(dt) - runs automatically as part of GameObject::update(), not
// something the demo drives by hand. Every action's key is rebindable (see
// setKey()); defaults are WASD + Space/LeftCtrl for up/down, look is active
// while the right mouse button is held.
class FreeFlyComponent : public ComponentBase<FreeFlyComponent>
{
public:
    enum Action
    {
        ACTION_FORWARD = 0,
        ACTION_BACK,
        ACTION_LEFT,
        ACTION_RIGHT,
        ACTION_UP,
        ACTION_DOWN,
        ACTION_COUNT
    };

    FreeFlyComponent();

    static const char* TypeName() { return "FreeFlyComponent"; }

    void setMoveSpeed(float unitsPerSecond) { mMoveSpeed = unitsPerSecond; }
    float getMoveSpeed() const { return mMoveSpeed; }

    void setLookSpeed(float radiansPerUnit) { mLookSpeed = radiansPerUnit; }
    float getLookSpeed() const { return mLookSpeed; }

    void setPitchLimit(float radians) { mPitchLimit = radians; }

    // Rebinds a single action's key (defaults: W/S/A/D/Space/LeftCtrl).
    void setKey(Action action, KeyCode key) { mKeys[action] = key; }
    KeyCode getKey(Action action) const { return mKeys[action]; }

    // Which mouse button must be held for mouse-look to apply (default
    // RIGHT). Ignored if requireLookButton is false.
    void setLookButton(MouseButton button) { mLookButton = button; }
    MouseButton getLookButton() const { return mLookButton; }

    // If false, mouse-look is always active regardless of lookButton (e.g.
    // for a relative-mouse "always looking" mode). Default true.
    void setRequireLookButton(bool require) { mRequireLookButton = require; }
    bool getRequireLookButton() const { return mRequireLookButton; }

    void setInvertY(bool invert) { mInvertY = invert; }
    bool getInvertY() const { return mInvertY; }

    // Master on/off switch - onUpdate() is a no-op while disabled, without
    // needing to remove/deactivate the whole component.
    void setEnabled(bool enabled) { mEnabled = enabled; }
    bool isEnabled() const { return mEnabled; }

protected:
    void onUpdate(float dt) override;

private:
    KeyCode mKeys[ACTION_COUNT];
    MouseButton mLookButton = RIGHT;
    bool mRequireLookButton = true;
    bool mInvertY = false;
    bool mEnabled = true;

    float mMoveSpeed = 5.0f;
    float mLookSpeed = 0.0025f;
    float mPitchLimit = 1.5533f; // ~89 degrees
    float mPitch = 0.0f;
};

} // namespace Scene
} // namespace Aurora

#endif
