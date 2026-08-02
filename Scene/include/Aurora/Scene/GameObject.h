#ifndef __Aurora_Scene_GameObject_H__
#define __Aurora_Scene_GameObject_H__

#include "Aurora/Scene/Component.h"
#include "Aurora/Math.h"
#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>
#include <utility>

namespace Aurora
{
    namespace Scene
    {

        using GameObjectId = uint64_t;


        enum GameObjectFlags : uint32_t
        {
            GOF_ACTIVE            = 1u << 0,
            GOF_VISIBLE           = 1u << 1,
            GOF_PENDING_DESTROY   = 1u << 2,
            GOF_HAS_BOUNDS        = 1u << 3,
            GOF_DEBUG_DRAW_BOUNDS = 1u << 4,
            GOF_DEBUG_DRAW_SUB_BOUNDS = 1u << 5,
            GOF_STATIC            = 1u << 6,
            GOF_DEBUG_DRAW_SKELETON = 1u << 7,
        };

        class GameObject
        {
        public:
            explicit GameObject(const std::string &name = "");
            ~GameObject();

            // --- Hierarchy (owning: a GameObject deletes its children) ---
            void addChild(GameObject *child);
            void removeChild(GameObject *child);

            template <class T = GameObject, class... Args>
            T *createChild(Args &&...args)
            {
                T *child = new T(std::forward<Args>(args)...);
                addChild(child);
                return child;
            }

            GameObject *getParent() const { return mParent; }
            const std::vector<GameObject *> &getChildren() const { return mChildren; }

            // --- Identity ---
            GameObjectId getId() const { return mId; }
            const std::string &getName() const { return mName; }
            void setName(const std::string &name) { mName = name; }
            const std::string &getTag() const { return mTag; }
            void setTag(const std::string &tag) { mTag = tag; }

            bool isActive() const { return getFlag(GOF_ACTIVE); }
            void setActive(bool active) { setFlag(GOF_ACTIVE, active); }
            bool isVisible() const { return getFlag(GOF_VISIBLE); }
            void setVisible(bool visible) { setFlag(GOF_VISIBLE, visible); }

            bool isStatic() const { return getFlag(GOF_STATIC); }
            void setStatic(bool isStatic) { setFlag(GOF_STATIC, isStatic); }

 
            bool isPendingDestroy() const { return getFlag(GOF_PENDING_DESTROY); }
            void destroy() { setFlag(GOF_PENDING_DESTROY, true); }

            // Generic flag access - use for debug/editor bits (GOF_DEBUG_*)
            // that don't warrant their own named accessor.
            bool getFlag(GameObjectFlags f) const { return (mFlags & f) != 0; }
            void setFlag(GameObjectFlags f, bool value)
            {
                if (value) mFlags |= f;
                else mFlags &= ~f;
            }

            // --- Components (owning) ---
            template <class T, class... Args>
            T *addComponent(Args &&...args)
            {
                T *c = new T(std::forward<Args>(args)...);
                attachComponent(c);
                return c;
            }

            template <class T>
            T *getComponent() const
            {
                auto it = mComponentByType.find(T::getStaticTypeId());
                return it != mComponentByType.end() ? static_cast<T *>(it->second) : nullptr;
            }

            // Attaches an already-constructed Component (e.g. one produced
            // by ComponentTypeRegistry::create() from a saved scene file,
            // where only the type name - not the concrete type - is known
            // at the call site). addComponent<T>() is the typed convenience
            // wrapper around this for everyone else.
            void attachComponent(Component *component);

            void removeComponent(Component *component);

            template <class T>
            void removeComponent()
            {
                if (T *c = getComponent<T>())
                    removeComponent(c);
            }

            const std::vector<Component *> &getComponents() const { return mComponents; }

            // --- Bounds (local-space AABB, for frustum culling) ---
            void setLocalBounds(const BoundingBox &bounds) { mLocalBounds = bounds; setFlag(GOF_HAS_BOUNDS, true); }
            const BoundingBox &getLocalBounds() const { return mLocalBounds; }
            bool hasBounds() const { return getFlag(GOF_HAS_BOUNDS); }
            BoundingBox getWorldBounds() const { return BoundingBox::TransformBoundingBox(mLocalBounds, getWorldTransform()); }

            // --- Transform (local, parent-relative) ---
            void setPosition(const Vec3 &pos);
            void setRotation(const Quaternion &rot);
            void setScale(const Vec3 &scale);
            const Vec3 &getPosition() const { return mLocalPosition; }
            const Quaternion &getRotation() const { return mLocalRotation; }
            const Vec3 &getScale() const { return mLocalScale; }

            enum TransformSpace
            {
                TS_LOCAL,
                TS_PARENT,
                TS_WORLD
            };

            void translate(const Vec3 &delta, TransformSpace relativeTo = TS_PARENT);
            void rotate(const Quaternion &delta, TransformSpace relativeTo = TS_LOCAL);
            void yaw(float radians, TransformSpace relativeTo = TS_LOCAL);
            void pitch(float radians, TransformSpace relativeTo = TS_LOCAL);
            void roll(float radians, TransformSpace relativeTo = TS_LOCAL);
            void lookAt(const Vec3 &worldTarget, const Vec3 &worldUp = Vec3(0.0f, 1.0f, 0.0f));

            void moveForward(float dist);
            void moveRight(float dist);
            void moveUp(float dist);

            // --- Transform (derived, world-space, lazily recomputed) ---
            const Vec3 &getWorldPosition() const;
            const Quaternion &getWorldRotation() const;
            const Vec3 &getWorldScale() const;
            const Mat4 &getWorldTransform() const;

            Mat4 getLocalTransform() const;

            Vec3 getForward() const;
            Vec3 getRight() const;
            Vec3 getUp() const;

            float distanceTo(const GameObject &other) const;
            Vec3 directionTo(const GameObject &other) const;

   
            void update(float dt);

        protected:
            virtual void onUpdate(float /*dt*/) {}

        private:
            void notifyTransformDirty();
            void updateDerived() const;

            GameObjectId mId;
            std::string mName;
            std::string mTag;
            uint32_t mFlags = GOF_ACTIVE | GOF_VISIBLE;

            BoundingBox mLocalBounds;

            GameObject *mParent = nullptr;
            std::vector<GameObject *> mChildren;
            std::vector<Component *> mComponents;
            std::unordered_map<ComponentTypeId, Component *> mComponentByType;

            Vec3 mLocalPosition = Vec3(0.0f, 0.0f, 0.0f);
            Quaternion mLocalRotation;
            Vec3 mLocalScale = Vec3(1.0f, 1.0f, 1.0f);

            mutable Vec3 mDerivedPosition = Vec3(0.0f, 0.0f, 0.0f);
            mutable Quaternion mDerivedRotation;
            mutable Vec3 mDerivedScale = Vec3(1.0f, 1.0f, 1.0f);
            mutable Mat4 mWorldMatrix;
            mutable bool mDirty = true;
        };

    }
} // namespace Aurora::Scene

#endif
