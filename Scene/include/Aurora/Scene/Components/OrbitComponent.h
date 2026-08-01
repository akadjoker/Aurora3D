#ifndef __Aurora_Scene_OrbitComponent_H__
#define __Aurora_Scene_OrbitComponent_H__

#include "Aurora/Scene/Component.h"
#include "Aurora/Platform/Input.h"

namespace Aurora
{
namespace Scene
{

class GameObject;

 
class OrbitComponent : public ComponentBase<OrbitComponent>
{
public:
    static const char* TypeName() { return "OrbitComponent"; }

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
    void setZoomSpeed(float unitsPerUnit) { mZoomSpeed = unitsPerUnit; }

    // Which mouse button must be held to drag-orbit (default LEFT). Ignored
    // if requireOrbitButton is false.
    void setOrbitButton(MouseButton button) { mOrbitButton = button; }
    MouseButton getOrbitButton() const { return mOrbitButton; }

    // If false, dragging orbits regardless of orbitButton. Default true.
    void setRequireOrbitButton(bool require) { mRequireOrbitButton = require; }
    bool getRequireOrbitButton() const { return mRequireOrbitButton; }

    void setInvertY(bool invert) { mInvertY = invert; }
    bool getInvertY() const { return mInvertY; }

    // Master on/off switch - onUpdate() is a no-op while disabled, without
    // needing to remove/deactivate the whole component.
    void setEnabled(bool enabled) { mEnabled = enabled; }
    bool isEnabled() const { return mEnabled; }

protected:
    void onUpdate(float dt) override;

private:
    GameObject* mTarget = nullptr;
    Vec3 mTargetPoint = Vec3(0.0f, 0.0f, 0.0f);

    MouseButton mOrbitButton = LEFT;
    bool mRequireOrbitButton = true;
    bool mInvertY = false;
    bool mEnabled = true;

    float mYaw = 0.0f;
    float mPitch = 0.3f;
    float mPitchLimit = 1.5f;

    float mDistance = 10.0f;
    float mMinDistance = 1.0f;
    float mMaxDistance = 100.0f;

    float mOrbitSpeed = 0.005f;
    float mZoomSpeed = 1.0f;
};

} // namespace Scene
} // namespace Aurora

#endif
