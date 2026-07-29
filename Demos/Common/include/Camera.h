 
#ifndef __Aurora_Camera_H__
#define __Aurora_Camera_H__

#include "Aurora/Math.h"

namespace Aurora
{

class Camera
{
public:
    Camera();

    void setPosition(const Vec3& pos) { mPosition = pos; }
    const Vec3& getPosition() const { return mPosition; }
    void move(const Vec3& delta) { mPosition += delta; }

    // Degrees. Yaw 0 / pitch 0 looks toward -Z (OpenGL convention).
    void setYawPitch(float yawDeg, float pitchDeg);
    float getYaw() const { return mYaw; }
    float getPitch() const { return mPitch; }
    void rotate(float deltaYawDeg, float deltaPitchDeg, float pitchMin = -89.0f, float pitchMax = 89.0f);

    // Points the camera at target, recomputing yaw/pitch from position.
    void lookAt(const Vec3& target);

    void setFOV(float fovDeg) { mFOV = fovDeg; }
    void setNearClip(float nearClip) { mNear = nearClip; }
    void setFarClip(float farClip) { mFar = farClip; }
    float getFOV() const { return mFOV; }
    float getNearClip() const { return mNear; }
    float getFarClip() const { return mFar; }

    Vec3 getForward() const;
    Vec3 getRight() const;
    Vec3 getUp() const;

    Mat4 getViewMatrix() const;
    Mat4 getProjectionMatrix(float aspect) const;

private:
    Vec3 mPosition;
    float mYaw;   // degrees
    float mPitch; // degrees
    float mFOV;
    float mNear;
    float mFar;
};

} // namespace Aurora

#endif
