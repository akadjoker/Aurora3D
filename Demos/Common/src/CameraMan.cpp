/** ****************************************************************************
  CameraMan implementation.
**************************************************************************** */
#include "CameraMan.h"
#include "Aurora/Platform/PlatformWindow.h"
#include "Aurora/Platform/Input.h"

namespace Aurora
{

CameraMan::CameraMan(Camera* camera)
    : mCamera(camera), mLooking(false),
      mMoveSpeed(90.0f), mSprintMultiplier(2.5f), mMouseSensitivity(0.15f)
{
}

void CameraMan::update(float dt, Platform::PlatformWindow* window)
{
    bool lookHeld = Input::IsMouseDown(LEFT);
    if (lookHeld && !mLooking)
        window->setRelativeMouseMode(true);
    else if (!lookHeld && mLooking)
        window->setRelativeMouseMode(false);
    mLooking = lookHeld;

    if (lookHeld)
    {
        Vec2 mouseDelta = Input::GetMouseDelta();
        mCamera->rotate(mouseDelta.x * mMouseSensitivity, -mouseDelta.y * mMouseSensitivity);
    }

    Vec3 forward = mCamera->getForward();
    Vec3 right = mCamera->getRight();
    Vec3 up = mCamera->getUp();

    float speed = mMoveSpeed * (Input::IsKeyDown(KEY_LEFT_SHIFT) ? mSprintMultiplier : 1.0f) * dt;
    Vec3 delta(0.0f);
    if (Input::IsKeyDown(KEY_W)) delta += forward * speed;
    if (Input::IsKeyDown(KEY_S)) delta -= forward * speed;
    if (Input::IsKeyDown(KEY_A)) delta -= right * speed;
    if (Input::IsKeyDown(KEY_D)) delta += right * speed;
    if (Input::IsKeyDown(KEY_E)) delta += up * speed;
    if (Input::IsKeyDown(KEY_Q)) delta -= up * speed;

    mCamera->move(delta);
}

} // namespace Aurora
