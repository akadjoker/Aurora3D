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
            return Mat4::Inverse(getOwner()->getWorldTransform());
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
