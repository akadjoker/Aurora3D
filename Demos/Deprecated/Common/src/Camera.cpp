/** ****************************************************************************
  Aurora Camera implementation.
**************************************************************************** */
#include "Camera.h"

namespace Aurora
{

Camera::Camera()
    : mYaw(0.0f), mPitch(0.0f), mFOV(45.0f), mNear(0.1f), mFar(1000.0f)
{
}

void Camera::setYawPitch(float yawDeg, float pitchDeg)
{
    mYaw = yawDeg;
    mPitch = pitchDeg;
}

void Camera::rotate(float deltaYawDeg, float deltaPitchDeg, float pitchMin, float pitchMax)
{
    mYaw += deltaYawDeg;
    mPitch = Clamp(mPitch + deltaPitchDeg, pitchMin, pitchMax);
}

void Camera::lookAt(const Vec3& target)
{
    Vec3 dir = (target - mPosition).normalized();
    mYaw = radToDeg(atan2f(dir.x, -dir.z));
    mPitch = radToDeg(asinf(Clamp(dir.y, -1.0f, 1.0f)));
}

Vec3 Camera::getForward() const
{
    float yawRad = degToRad(mYaw);
    float pitchRad = degToRad(mPitch);
    return Vec3(sinf(yawRad) * cosf(pitchRad),
                sinf(pitchRad),
                -cosf(yawRad) * cosf(pitchRad));
}

Vec3 Camera::getRight() const
{
    return Vec3::Cross(getForward(), Vec3(0.0f, 1.0f, 0.0f)).normalized();
}

Vec3 Camera::getUp() const
{
    Vec3 forward = getForward();
    return Vec3::Cross(getRight(), forward);
}

Mat4 Camera::getViewMatrix() const
{
    return Mat4::LookAt(mPosition, mPosition + getForward(), Vec3(0.0f, 1.0f, 0.0f));
}

Mat4 Camera::getProjectionMatrix(float aspect) const
{
    return Mat4::Perspective(mFOV, aspect, mNear, mFar);
}

} // namespace Aurora
