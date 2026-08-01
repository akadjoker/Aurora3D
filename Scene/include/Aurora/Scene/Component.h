#ifndef __Aurora_Scene_Component_H__
#define __Aurora_Scene_Component_H__

#include <cstdint>
#include <string>
#include <unordered_map>

namespace Aurora
{
    namespace Scene
    {

        class GameObject;

        using ComponentTypeId = uint32_t;

        class Component;

        // Maps a component's string type name (as written in a saved scene
        // file) to both a numeric id (for the fast getComponent<T>() lookup)
        // and a factory (for deserialize(), which only has the type name to
        // go on). Every new Component subclass registers itself here once,
        // via AURORA_REGISTER_COMPONENT(Type) in its .cpp - see
        // ComponentRegistration.h - so the serializer never needs a central
        // switch statement updated per component.
        class ComponentTypeRegistry
        {
        public:
            template <class T>
            static ComponentTypeId id()
            {
                static const ComponentTypeId sId = sNextId++;
                return sId;
            }

            using FactoryFn = Component *(*)();

            static void registerFactory(const std::string &typeName, FactoryFn factory)
            {
                factories()[typeName] = factory;
            }

            // Returns a freshly heap-allocated, default-constructed
            // Component of the named type, or null if nothing registered
            // under that name (e.g. a scene file saved by a newer build
            // referencing a component this build doesn't know about).
            static Component *create(const std::string &typeName)
            {
                auto it = factories().find(typeName);
                return it != factories().end() ? it->second() : nullptr;
            }

        private:
            static ComponentTypeId sNextId;
            static std::unordered_map<std::string, FactoryFn> &factories()
            {
                static std::unordered_map<std::string, FactoryFn> sFactories;
                return sFactories;
            }
        };

        class Component
        {
        public:
            explicit Component(const std::string &name = "") : mName(name) {}
            virtual ~Component() = default;

            GameObject *getOwner() const { return mOwner; }

            bool isActive() const { return mActive; }
            void setActive(bool active) { mActive = active; }

            const std::string &getName() const { return mName; }
            void setName(const std::string &name) { mName = name; }

            virtual ComponentTypeId getTypeId() const = 0;

            // String type name used by SceneSerializer to identify which
            // concrete Component to recreate from a saved scene file. Every
            // concrete subclass gets this for free from ComponentBase<T> as
            // long as it defines "static const char* TypeName()". No JSON
            // dependency here - actual field (de)serialization lives entirely
            // in Scene/SceneSerializer.{h,cpp}, one function per component
            // type, so nlohmann/json.hpp is included in exactly one
            // translation unit instead of every component file.
            virtual const char *getTypeName() const = 0;

            // Called once when attached to / detached from a GameObject.
            virtual void onAttach() {}
            virtual void onDetach() {}
            virtual void onUpdate(float /*dt*/) {}

        private:
            friend class GameObject;
            GameObject *mOwner = nullptr;
            bool mActive = true;
            std::string mName;
        };


        template <class Derived>
        class ComponentBase : public Component
        {
        public:
            using Component::Component;

            static ComponentTypeId getStaticTypeId() { return ComponentTypeRegistry::id<Derived>(); }
            ComponentTypeId getTypeId() const override { return getStaticTypeId(); }
            const char *getTypeName() const override { return Derived::TypeName(); }
        };

    }
} // namespace Aurora::Scene

#endif
