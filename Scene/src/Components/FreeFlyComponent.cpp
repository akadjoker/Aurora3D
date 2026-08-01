#include "Aurora/Scene/Components/FreeFlyComponent.h"
#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/ComponentRegistration.h"

namespace Aurora
{
namespace Scene
{

FreeFlyComponent::FreeFlyComponent()
{
    mKeys[ACTION_FORWARD] = KEY_W;
    mKeys[ACTION_BACK] = KEY_S;
    mKeys[ACTION_LEFT] = KEY_A;
    mKeys[ACTION_RIGHT] = KEY_D;
    mKeys[ACTION_UP] = KEY_SPACE;
    mKeys[ACTION_DOWN] = KEY_LEFT_CONTROL;
}

void FreeFlyComponent::onUpdate(float dt)
{
    if (!mEnabled) return;

    GameObject* go = getOwner();
    if (!go) return;

    const float forward = (Input::IsKeyDown(mKeys[ACTION_FORWARD]) ? 1.0f : 0.0f)
                         - (Input::IsKeyDown(mKeys[ACTION_BACK]) ? 1.0f : 0.0f);
    const float right = (Input::IsKeyDown(mKeys[ACTION_RIGHT]) ? 1.0f : 0.0f)
                       - (Input::IsKeyDown(mKeys[ACTION_LEFT]) ? 1.0f : 0.0f);
    const float up = (Input::IsKeyDown(mKeys[ACTION_UP]) ? 1.0f : 0.0f)
                    - (Input::IsKeyDown(mKeys[ACTION_DOWN]) ? 1.0f : 0.0f);

    const float dist = mMoveSpeed * dt;
    if (forward != 0.0f) go->moveForward(forward * dist);
    if (right != 0.0f) go->moveRight(right * dist);
    if (up != 0.0f) go->moveUp(up * dist);

    if (mRequireLookButton && !Input::IsMouseDown(mLookButton)) return;

    Vec2 delta = Input::GetMouseDelta();
    const float yawDelta = -delta.x * mLookSpeed;
    float pitchDelta = (mInvertY ? delta.y : -delta.y) * mLookSpeed;

    // Clamp accumulated pitch (tracked separately since yaw/pitch compound
    // as quaternions - there's no single "current pitch" to read back).
    float newPitch = mPitch + pitchDelta;
    if (newPitch > mPitchLimit) pitchDelta = mPitchLimit - mPitch;
    else if (newPitch < -mPitchLimit) pitchDelta = -mPitchLimit - mPitch;
    mPitch += pitchDelta;

    // Yaw around the parent's up axis (world up for a top-level rig) so
    // looking around never rolls the camera; pitch around the local right
    // axis produced by that yaw.
    go->yaw(yawDelta, GameObject::TS_PARENT);
    go->pitch(pitchDelta, GameObject::TS_LOCAL);
}

AURORA_REGISTER_COMPONENT(FreeFlyComponent)

} // namespace Scene
} // namespace Aurora
