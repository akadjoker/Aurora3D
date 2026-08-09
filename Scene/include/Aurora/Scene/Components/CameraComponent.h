#ifndef __Aurora_Scene_CameraComponent_H__
#define __Aurora_Scene_CameraComponent_H__

#include "Aurora/Scene/Component.h"
#include "Aurora/Math.h"

namespace Aurora
{
    namespace Scene
    {

        class CameraComponent : public ComponentBase<CameraComponent>
        {
        public:
            enum ProjectionType
            {
                PT_PERSPECTIVE,
                PT_ORTHOGRAPHIC
            };

            explicit CameraComponent(const std::string &name = "");

            static const char *TypeName() { return "CameraComponent"; }

            void setProjectionType(ProjectionType type) { mProjType = type; }
            ProjectionType getProjectionType() const { return mProjType; }

            void setFOV(float degrees) { mFOV = degrees; }
            void setOrthoHeight(float height) { mOrthoHeight = height; }
            void setNearClip(float n) { mNear = n; }
            void setFarClip(float f) { mFar = f; }
            float getFOV() const { return mFOV; }
            float getOrthoHeight() const { return mOrthoHeight; }
            float getNearClip() const { return mNear; }
            float getFarClip() const { return mFar; }

            // Both require the component to be attached (a valid getOwner()).
            // getViewMatrix() reflects the whole scene across mReflectPlane
            // first when isReflected() - see enableReflection().
            Mat4 getViewMatrix() const;
            Mat4 getProjectionMatrix(float aspect) const;

            // Planar mirror camera for a horizontal water/mirror surface at
            // world Y = planeHeight: reflects the whole scene across that
            // plane without moving the camera's own transform. A water
            // reflection pass calls this, renders normally through
            // Scene::render(), then disableReflection()s afterward - the
            // mirroring lives entirely in getViewMatrix()'s matrix math, not
            // in per-demo eye/forward/up flipping.
            void enableReflection(float planeHeight) { mReflect = true; mReflectHeight = planeHeight; }
            void disableReflection() { mReflect = false; }
            bool isReflected() const { return mReflect; }

            // Rebuilt fresh each call (cheap - 6 planes from a 4x4 multiply),
            // not cached, since the owner's transform can change every frame.
            Frustum getFrustum(float aspect) const;
            bool isVisible(const BoundingBox& worldBounds, float aspect) const { return getFrustum(aspect).ContainsBox(worldBounds); }

        private:
            ProjectionType mProjType = PT_PERSPECTIVE;
            float mFOV = 60.0f;
            float mOrthoHeight = 10.0f;
            float mNear = 0.1f;
            float mFar = 1000.0f;
            bool mReflect = false;
            float mReflectHeight = 0.0f;
        };

    }
} // namespace Aurora::Scene

#endif
