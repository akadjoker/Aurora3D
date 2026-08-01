#ifndef __Aurora_Scene_MayaComponent_H__
#define __Aurora_Scene_MayaComponent_H__

#include "Aurora/Scene/Component.h"
#include "Aurora/Math.h"
#include "Aurora/Platform/Input.h"

namespace Aurora
{
namespace Scene
{

class GameObject;

// Maya-style camera navigation around a target (a GameObject, tracked
// live, or a fixed point): hold modifierKey (default LeftAlt) plus drag a
// mouse button - orbitButton (default LEFT) orbits, panButton (default
// MIDDLE) pans, dollyButton (default RIGHT) dollies; the scroll wheel also
// zooms regardless of the modifier. Panning switches from tracking a
// GameObject target to a fixed point (the panned-to position) - matches
// Maya's own behaviour of losing framing on the object once you pan.
// Polls Input itself every onUpdate(dt). Assumes the owner is a top-level
// GameObject (no parent) - it drives local position directly, and local ==
// world without a parent.
class MayaComponent : public ComponentBase<MayaComponent>
{
public:
    static const char* TypeName() { return "MayaComponent"; }

    void setTarget(GameObject* target) { mTarget = target; }
    void setTargetPoint(const Vec3& p) { mTarget = nullptr; mTargetPoint = p; }

    void setDistance(float d) { mDistance = d; }
    float getDistance() const { return mDistance; }
    void setDistanceLimits(float minDistance, float maxDistance) { mMinDistance = minDistance; mMaxDistance = maxDistance; }

    void setYawPitch(float yaw, float pitch) { mYaw = yaw; mPitch = pitch; }
    float getYaw() const { return mYaw; }
    float getPitch() const { return mPitch; }
    void setPitchLimit(float radians) { mPitchLimit = radians; }

    void setOrbitSpeed(float radiansPerUnit) { mOrbitSpeed = radiansPerUnit; }
    void setPanSpeed(float unitsPerUnit) { mPanSpeed = unitsPerUnit; }
    void setZoomSpeed(float unitsPerUnit) { mZoomSpeed = unitsPerUnit; }

    // The held modifier key (default LeftAlt) that gates every drag action.
    void setModifierKey(KeyCode key) { mModifierKey = key; }
    KeyCode getModifierKey() const { return mModifierKey; }

    void setOrbitButton(MouseButton button) { mOrbitButton = button; }
    void setPanButton(MouseButton button) { mPanButton = button; }
    void setDollyButton(MouseButton button) { mDollyButton = button; }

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
    GameObject* mTarget = nullptr;
    Vec3 mTargetPoint = Vec3(0.0f, 0.0f, 0.0f);

    KeyCode mModifierKey = KEY_LEFT_ALT;
    MouseButton mOrbitButton = LEFT;
    MouseButton mPanButton = MIDDLE;
    MouseButton mDollyButton = RIGHT;
    bool mInvertY = false;
    bool mEnabled = true;

    float mYaw = 0.0f;
    float mPitch = 0.3f;
    float mPitchLimit = 1.5f;

    float mDistance = 10.0f;
    float mMinDistance = 1.0f;
    float mMaxDistance = 100.0f;

    float mOrbitSpeed = 0.005f;
    float mPanSpeed = 0.01f;
    float mZoomSpeed = 1.0f;
};

} // namespace Scene
} // namespace Aurora

#endif
