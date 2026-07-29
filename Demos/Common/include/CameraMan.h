 
#ifndef __Aurora_Demos_CameraMan_H__
#define __Aurora_Demos_CameraMan_H__

#include "Camera.h"

namespace Aurora
{
namespace Platform
{
class PlatformWindow;
}

// Hold the look button to mouse-look; WASD to move, Q/E down/up, Shift to sprint.
class CameraMan
{
public:
    explicit CameraMan(Camera* camera);

    void update(float dt, Platform::PlatformWindow* window);

    void setMoveSpeed(float unitsPerSecond) { mMoveSpeed = unitsPerSecond; }
    void setSprintMultiplier(float multiplier) { mSprintMultiplier = multiplier; }
    void setMouseSensitivity(float sensitivity) { mMouseSensitivity = sensitivity; }

private:
    Camera* mCamera;
    bool mLooking;
    float mMoveSpeed;
    float mSprintMultiplier;
    float mMouseSensitivity;
};

} // namespace Aurora

#endif
