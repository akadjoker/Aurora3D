#ifndef __Aurora_Scene_SceneSerializer_H__
#define __Aurora_Scene_SceneSerializer_H__

#include <string>

namespace Aurora
{
    namespace Scene
    {

        class Scene;

        // Saves/loads a Scene's whole GameObject/Component tree to/from one
        // JSON file. This header stays JSON-free on purpose - the only
        // translation unit in the whole engine that includes
        // nlohmann/json.hpp is SceneSerializer.cpp. Every (de)serialization
        // function for every component type lives there too, organized as
        // one function per type, instead of spreading JSON code (and the
        // json.hpp include, which is expensive to compile) across every
        // component's own header/cpp.
        //
        // Adding a new serializable Component: give it a
        // "static const char* TypeName()" and an AURORA_REGISTER_COMPONENT
        // call in its own .cpp (see ComponentRegistration.h) so it can be
        // recreated by name, then add its read/write case to the dispatch
        // tables at the top of SceneSerializer.cpp. A component with no
        // entry there still round-trips (attach/detach, type identity) - it
        // just won't persist its own fields yet.
        class SceneSerializer
        {
        public:
            static bool save(const Scene &scene, const std::string &path);
            static bool load(Scene &scene, const std::string &path);
        };

    }
} // namespace Aurora::Scene

#endif
