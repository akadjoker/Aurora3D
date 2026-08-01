#ifndef __Aurora_Scene_ComponentRegistration_H__
#define __Aurora_Scene_ComponentRegistration_H__

#include "Aurora/Scene/Component.h"

// Drop this once at file scope in a Component subclass's .cpp (not the
// header) to make it deserializable by name. Registration runs before
// main() via static initialization, so a scene file can reference the
// component purely by Type::TypeName() without anything else knowing the
// concrete class exists.
#define AURORA_REGISTER_COMPONENT(Type)                                              \
    namespace                                                                        \
    {                                                                                \
        struct Type##_ComponentRegistrar                                             \
        {                                                                            \
            Type##_ComponentRegistrar()                                              \
            {                                                                        \
                ::Aurora::Scene::ComponentTypeRegistry::registerFactory(             \
                    Type::TypeName(),                                                \
                    []() -> ::Aurora::Scene::Component * { return new Type(); });    \
            }                                                                        \
        };                                                                           \
        static Type##_ComponentRegistrar g_##Type##_componentRegistrar;              \
    }

#endif
