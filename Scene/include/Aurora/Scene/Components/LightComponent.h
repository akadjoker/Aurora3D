#ifndef __Aurora_Scene_LightComponent_H__
#define __Aurora_Scene_LightComponent_H__

#include "Aurora/Scene/Component.h"
#include "Aurora/Light.h"

namespace Aurora
{
    namespace Scene
    {

        class LightComponent : public ComponentBase<LightComponent>
        {
        public:
            explicit LightComponent(LightType type = LT_POINT) : mLight(type) {}

            static const char *TypeName() { return "LightComponent"; }

            Light &getLight() { return mLight; }
            const Light &getLight() const { return mLight; }

        private:
            Light mLight;
        };

    } // namespace Scene
} // namespace Aurora

#endif
