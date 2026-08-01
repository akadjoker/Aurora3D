#include "Aurora/Scene/Components/FpsComponent.h"
#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/ComponentRegistration.h"

namespace Aurora
{
namespace Scene
{

FpsComponent::FpsComponent()
{
    mKeys[ACTION_FORWARD] = KEY_W;
    mKeys[ACTION_BACK] = KEY_S;
    mKeys[ACTION_LEFT] = KEY_A;
    mKeys[ACTION_RIGHT] = KEY_D;
    mKeys[ACTION_UP] = KEY_SPACE;
    mKeys[ACTION_DOWN] = KEY_LEFT_CONTROL;
}

void FpsComponent::onUpdate(float dt)
{
    if (!mEnabled) return;

    GameObject* go = getOwner();
    if (!go) return;

    const float forwardInput = (Input::IsKeyDown(mKeys[ACTION_FORWARD]) ? 1.0f : 0.0f)
                              - (Input::IsKeyDown(mKeys[ACTION_BACK]) ? 1.0f : 0.0f);
    const float rightInput = (Input::IsKeyDown(mKeys[ACTION_RIGHT]) ? 1.0f : 0.0f)
                            - (Input::IsKeyDown(mKeys[ACTION_LEFT]) ? 1.0f : 0.0f);
    const float upInput = (Input::IsKeyDown(mKeys[ACTION_UP]) ? 1.0f : 0.0f)
                         - (Input::IsKeyDown(mKeys[ACTION_DOWN]) ? 1.0f : 0.0f);

    // Flatten forward/right onto the world XZ plane so looking up/down
    // doesn't climb or dive - the one real difference from FreeFlyComponent.
    Vec3 forward = go->getForward();
    forward.y = 0.0f;
    if (forward.length_squared() > 0.0001f) forward = forward.normalized();

    Vec3 right = go->getRight();
    right.y = 0.0f;
    if (right.length_squared() > 0.0001f) right = right.normalized();

    const float dist = mMoveSpeed * dt;
    Vec3 move = forward * (forwardInput * dist) + right * (rightInput * dist) + Vec3(0.0f, upInput * dist, 0.0f);
    go->translate(move, GameObject::TS_WORLD);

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

    go->yaw(yawDelta, GameObject::TS_PARENT);
    go->pitch(pitchDelta, GameObject::TS_LOCAL);
}

AURORA_REGISTER_COMPONENT(FpsComponent)

} // namespace Scene
} // namespace Aurora
