#ifndef __Aurora_Scene_FpsComponent_H__
#define __Aurora_Scene_FpsComponent_H__

#include "Aurora/Scene/Component.h"
#include "Aurora/Platform/Input.h"

namespace Aurora
{
namespace Scene
{

// First-person-shooter movement: WASD stays on the horizontal (world XZ)
// plane regardless of look pitch - unlike FreeFlyComponent, pressing
// forward while looking up/down doesn't climb or dive. Mouse-look otherwise
// works the same as FreeFlyComponent (yaw around parent up, pitch around
// local right, clamped). Polls Input itself every onUpdate(dt); every
// action's key is rebindable, defaults are WASD + Space/LeftCtrl for
// up/down (e.g. a fly-cam-in-FPS-mode noclip toggle), look is active while
// the right mouse button is held.
class FpsComponent : public ComponentBase<FpsComponent>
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

    FpsComponent();

    static const char* TypeName() { return "FpsComponent"; }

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

    void setRequireLookButton(bool require) { mRequireLookButton = require; }
    bool getRequireLookButton() const { return mRequireLookButton; }

    void setInvertY(bool invert) { mInvertY = invert; }
    bool getInvertY() const { return mInvertY; }

    // Master on/off switch - onUpdate() is a no-op while disabled, without
    // needing to remove/deactivate the whole component. Set this false on
    // every other camera-control component sharing this GameObject before
    // enabling this one - components don't coordinate with each other, so
    // more than one enabled at once fights over the same transform (last
    // one in GameObject::update()'s component list wins each frame).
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
