#include "Aurora/Scene/Components/MayaComponent.h"
#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/ComponentRegistration.h"
#include <cmath>

namespace Aurora
{
namespace Scene
{

void MayaComponent::onUpdate(float /*dt*/)
{
    if (!mEnabled) return;

    GameObject* go = getOwner();
    if (!go) return;

    Vec3 target = mTarget ? mTarget->getWorldPosition() : mTargetPoint;
    const bool modifierHeld = Input::IsKeyDown(mModifierKey);

    if (modifierHeld && Input::IsMouseDown(mOrbitButton))
    {
        Vec2 delta = Input::GetMouseDelta();
        mYaw += delta.x * mOrbitSpeed;
        mPitch += (mInvertY ? -delta.y : delta.y) * mOrbitSpeed;
        if (mPitch > mPitchLimit) mPitch = mPitchLimit;
        else if (mPitch < -mPitchLimit) mPitch = -mPitchLimit;
    }
    else if (modifierHeld && Input::IsMouseDown(mPanButton))
    {
        Vec2 delta = Input::GetMouseDelta();
        Vec3 pan = go->getRight() * (-delta.x * mPanSpeed) + go->getUp() * (delta.y * mPanSpeed);
        target += pan;
        mTarget = nullptr;
        mTargetPoint = target;
    }
    else if (modifierHeld && Input::IsMouseDown(mDollyButton))
    {
        Vec2 delta = Input::GetMouseDelta();
        mDistance -= delta.x * mZoomSpeed * 0.05f;
        if (mDistance < mMinDistance) mDistance = mMinDistance;
        else if (mDistance > mMaxDistance) mDistance = mMaxDistance;
    }

    const float wheel = Input::GetMouseWheelMoveV();
    if (wheel != 0.0f)
    {
        mDistance -= wheel * mZoomSpeed;
        if (mDistance < mMinDistance) mDistance = mMinDistance;
        else if (mDistance > mMaxDistance) mDistance = mMaxDistance;
    }

    const float cy = cosf(mYaw), sy = sinf(mYaw);
    const float cp = cosf(mPitch), sp = sinf(mPitch);
    // Spherical -> cartesian, matching the engine's forward = -Z convention
    // (yaw=0,pitch=0 sits behind the target looking down -Z).
    Vec3 offset(cp * sy, sp, cp * cy);

    go->setPosition(target + offset * mDistance);
    go->lookAt(target);
}

AURORA_REGISTER_COMPONENT(MayaComponent)

} // namespace Scene
} // namespace Aurora
