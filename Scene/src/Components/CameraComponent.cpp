#include "Aurora/Scene/Components/CameraComponent.h"
#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/ComponentRegistration.h"

namespace Aurora
{
    namespace Scene
    {

        CameraComponent::CameraComponent(const std::string &name)
            : ComponentBase<CameraComponent>(name)
        {
        }

        Mat4 CameraComponent::getViewMatrix() const
        {
            Mat4 view = Mat4::Inverse(getOwner()->getWorldTransform());
            if (!mReflect) return view;

            // Mirror the world across y = mReflectHeight (y' = 2h - y), then
            // flip view-space Y so the camera keeps its up vector - equivalent
            // to placing the camera below the surface with its pitch inverted.
            // The two flips cancel: the result is a proper rotation, so
            // triangle winding/culling needs no separate compensation.
            Mat4 mirror = Mat4::Identity();
            mirror.c[1][1] = -1.0f;
            mirror.c[3][1] = 2.0f * mReflectHeight;

            Mat4 flipY = Mat4::Identity();
            flipY.c[1][1] = -1.0f;

            return flipY * (view * mirror);
        }

        Mat4 CameraComponent::getProjectionMatrix(float aspect) const
        {
            if (mProjType == PT_PERSPECTIVE)
                return Mat4::Perspective(mFOV, aspect, mNear, mFar);

            float halfH = mOrthoHeight * 0.5f;
            float halfW = halfH * aspect;
            return Mat4::Ortho(-halfW, halfW, -halfH, halfH, mNear, mFar);
        }

        Frustum CameraComponent::getFrustum(float aspect) const
        {
            Frustum f;
            f.build(getViewMatrix(), getProjectionMatrix(aspect));
            return f;
        }

        AURORA_REGISTER_COMPONENT(CameraComponent)

    }
} // namespace Aurora::Scene
