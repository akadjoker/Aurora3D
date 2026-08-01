#include "Aurora/Scene/Components/OrbitComponent.h"
#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/ComponentRegistration.h"
#include <cmath>

namespace Aurora
{
namespace Scene
{

void OrbitComponent::onUpdate(float /*dt*/)
{
    if (!mEnabled) return;

    GameObject* go = getOwner();
    if (!go) return;

    if (!mRequireOrbitButton || Input::IsMouseDown(mOrbitButton))
    {
        Vec2 delta = Input::GetMouseDelta();
        mYaw += delta.x * mOrbitSpeed;
        mPitch += (mInvertY ? -delta.y : delta.y) * mOrbitSpeed;
        if (mPitch > mPitchLimit) mPitch = mPitchLimit;
        else if (mPitch < -mPitchLimit) mPitch = -mPitchLimit;
    }

    const float wheel = Input::GetMouseWheelMoveV();
    if (wheel != 0.0f)
    {
        mDistance -= wheel * mZoomSpeed;
        if (mDistance < mMinDistance) mDistance = mMinDistance;
        else if (mDistance > mMaxDistance) mDistance = mMaxDistance;
    }

    Vec3 target = mTarget ? mTarget->getWorldPosition() : mTargetPoint;

    const float cy = cosf(mYaw), sy = sinf(mYaw);
    const float cp = cosf(mPitch), sp = sinf(mPitch);
    // Spherical -> cartesian, matching the engine's forward = -Z convention
    // (yaw=0,pitch=0 sits behind the target looking down -Z).
    Vec3 offset(cp * sy, sp, cp * cy);

    go->setPosition(target + offset * mDistance);
    go->lookAt(target);
}

AURORA_REGISTER_COMPONENT(OrbitComponent)

} // namespace Scene
} // namespace Aurora
