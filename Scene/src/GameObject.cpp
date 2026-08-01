#include "Aurora/Scene/GameObject.h"
#include "Aurora/Log.h"
#include <algorithm>
#include <atomic>

namespace Aurora
{
    namespace Scene
    {

        namespace
        {
            std::atomic<GameObjectId> gNextId{1};

            inline Vec3 mulComponents(const Vec3 &a, const Vec3 &b)
            {
                return Vec3(a.x * b.x, a.y * b.y, a.z * b.z);
            }
        }

        GameObject::GameObject(const std::string &name)
            : mId(gNextId++), mName(name)
        {
        }

        GameObject::~GameObject()
        {
            for (Component *c : mComponents)
            {
                c->onDetach();
                delete c;
            }
            mComponents.clear();

            for (GameObject *child : mChildren)
                delete child;
            mChildren.clear();
        }

        // --- Hierarchy ---

        void GameObject::addChild(GameObject *child)
        {
            if (!child || child == this || child->mParent == this)
                return;

            // Reject a cycle outright, in every build - see notifyTransformDirty()/
            // update(): a cycle would make either recurse forever.
            for (GameObject *p = mParent; p; p = p->mParent)
            {
                if (p == child)
                {
                    Log::error("GameObject::addChild: refusing to parent '%s' under '%s' - would create a cycle",
                               child->getName().c_str(), getName().c_str());
                    return;
                }
            }

            // Re-parenting: detach from whoever currently owns child first, so
            // there's never a moment where two parents both think they own it.
            if (child->mParent)
                child->mParent->removeChild(child);

            child->mParent = this;
            mChildren.push_back(child);
            child->notifyTransformDirty();
        }

        void GameObject::removeChild(GameObject *child)
        {
            auto it = std::find(mChildren.begin(), mChildren.end(), child);
            if (it == mChildren.end())
                return;
            *it = mChildren.back(); // swap-and-pop: avoids shifting every element after it, unlike erase()
            mChildren.pop_back();
            child->mParent = nullptr;
            child->notifyTransformDirty();
        }

        // --- Components ---

        void GameObject::attachComponent(Component *c)
        {
            c->mOwner = this;
            mComponents.push_back(c);
            mComponentByType[c->getTypeId()] = c;
            c->onAttach();
        }

        void GameObject::removeComponent(Component *component)
        {
            auto it = std::find(mComponents.begin(), mComponents.end(), component);
            if (it == mComponents.end())
                return;
            *it = mComponents.back(); // swap-and-pop: avoids shifting every element after it, unlike erase()
            mComponents.pop_back();
            mComponentByType.erase(component->getTypeId());
            component->onDetach();
            component->mOwner = nullptr;
            delete component;
        }

        // --- Update ---

        void GameObject::update(float dt)
        {
            if (!getFlag(GOF_ACTIVE) || getFlag(GOF_PENDING_DESTROY))
                return;
            // Static objects skip per-frame component updates — their
            // transforms are settled and their components don't animate.
            // Children are still visited: a static parent can have
            // non-static children (e.g. a windmill base + rotating blades).
            if (!getFlag(GOF_STATIC))
            {
                onUpdate(dt);
                for (Component *c : mComponents)
                    if (c->isActive())
                        c->onUpdate(dt);
            }
            for (GameObject *child : mChildren)
                child->update(dt);
        }

        // --- Local transform ---

        void GameObject::setPosition(const Vec3 &pos)
        {
            mLocalPosition = pos;
            notifyTransformDirty();
        }
        void GameObject::setRotation(const Quaternion &rot)
        {
            mLocalRotation = rot;
            notifyTransformDirty();
        }
        void GameObject::setScale(const Vec3 &scale)
        {
            mLocalScale = scale;
            notifyTransformDirty();
        }

        void GameObject::translate(const Vec3 &d, TransformSpace relativeTo)
        {
            switch (relativeTo)
            {
            case TS_LOCAL:
                mLocalPosition += mLocalRotation.rotateVector(d);
                break;
            case TS_PARENT:
                mLocalPosition += d;
                break;
            case TS_WORLD:
                mLocalPosition += mParent ? mParent->getWorldRotation().inverted().rotateVector(d) : d;
                break;
            }
            notifyTransformDirty();
        }

        void GameObject::rotate(const Quaternion &q, TransformSpace relativeTo)
        {
            switch (relativeTo)
            {
            case TS_LOCAL:
                mLocalRotation = mLocalRotation * q;
                break;
            case TS_PARENT:
                mLocalRotation = q * mLocalRotation;
                break;
            case TS_WORLD:
            {
                Quaternion derived = getWorldRotation();
                mLocalRotation = mLocalRotation * derived.inverted() * q * derived;
                break;
            }
            }
            mLocalRotation.normalize();
            notifyTransformDirty();
        }

        void GameObject::yaw(float radians, TransformSpace relativeTo)
        {
            rotate(Quaternion::FromAxisAngle(Vec3(0.0f, 1.0f, 0.0f), radians), relativeTo);
        }

        void GameObject::pitch(float radians, TransformSpace relativeTo)
        {
            rotate(Quaternion::FromAxisAngle(Vec3(1.0f, 0.0f, 0.0f), radians), relativeTo);
        }

        void GameObject::roll(float radians, TransformSpace relativeTo)
        {
            rotate(Quaternion::FromAxisAngle(Vec3(0.0f, 0.0f, 1.0f), radians), relativeTo);
        }

        void GameObject::lookAt(const Vec3 &worldTarget, const Vec3 &worldUp)
        {
            Vec3 forward = (worldTarget - getWorldPosition()).normalized();
            if (forward.length_squared() <= 0.0f)
                return;

            Quaternion desiredWorld = Quaternion::LookRotation(forward * -1.0f, worldUp);
            setRotation(mParent ? mParent->getWorldRotation().inverted() * desiredWorld : desiredWorld);
        }

        void GameObject::moveForward(float dist) { translate(Vec3(0.0f, 0.0f, -1.0f) * dist, TS_LOCAL); }
        void GameObject::moveRight(float dist) { translate(Vec3(1.0f, 0.0f, 0.0f) * dist, TS_LOCAL); }
        void GameObject::moveUp(float dist) { translate(Vec3(0.0f, 1.0f, 0.0f) * dist, TS_LOCAL); }

        // --- Derived (world) transform ---

        void GameObject::notifyTransformDirty()
        {
            if (mDirty)
                return;
            mDirty = true;
            for (GameObject *c : mChildren)
                c->notifyTransformDirty();
        }

        void GameObject::updateDerived() const
        {
            if (!mDirty)
                return;

            if (mParent)
            {
                mParent->updateDerived();
                mDerivedRotation = mParent->mDerivedRotation * mLocalRotation;
                mDerivedScale = mulComponents(mParent->mDerivedScale, mLocalScale);
                mDerivedPosition = mParent->mDerivedRotation.rotateVector(mulComponents(mParent->mDerivedScale, mLocalPosition)) + mParent->mDerivedPosition;
            }
            else
            {
                mDerivedPosition = mLocalPosition;
                mDerivedRotation = mLocalRotation;
                mDerivedScale = mLocalScale;
            }

            mWorldMatrix = Mat4::Translate(mDerivedPosition) * Mat4::Rotate(mDerivedRotation) * Mat4::Scale(mDerivedScale.x, mDerivedScale.y, mDerivedScale.z);
            mDirty = false;
        }

        const Vec3 &GameObject::getWorldPosition() const
        {
            updateDerived();
            return mDerivedPosition;
        }
        const Quaternion &GameObject::getWorldRotation() const
        {
            updateDerived();
            return mDerivedRotation;
        }
        const Vec3 &GameObject::getWorldScale() const
        {
            updateDerived();
            return mDerivedScale;
        }
        const Mat4 &GameObject::getWorldTransform() const
        {
            updateDerived();
            return mWorldMatrix;
        }

        Mat4 GameObject::getLocalTransform() const
        {
            return Mat4::Translate(mLocalPosition) * Mat4::Rotate(mLocalRotation) * Mat4::Scale(mLocalScale.x, mLocalScale.y, mLocalScale.z);
        }

        Vec3 GameObject::getForward() const { return getWorldRotation().rotateVector(Vec3(0.0f, 0.0f, -1.0f)); }
        Vec3 GameObject::getRight() const { return getWorldRotation().rotateVector(Vec3(1.0f, 0.0f, 0.0f)); }
        Vec3 GameObject::getUp() const { return getWorldRotation().rotateVector(Vec3(0.0f, 1.0f, 0.0f)); }

        float GameObject::distanceTo(const GameObject &other) const
        {
            return (other.getWorldPosition() - getWorldPosition()).length();
        }

        Vec3 GameObject::directionTo(const GameObject &other) const
        {
            return (other.getWorldPosition() - getWorldPosition()).normalized();
        }

    }
} // namespace Aurora::Scene
