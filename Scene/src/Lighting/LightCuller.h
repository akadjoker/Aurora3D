#ifndef __Aurora_Scene_Lighting_LightCuller_H__
#define __Aurora_Scene_Lighting_LightCuller_H__

#include "Aurora/Math.h"
#include <vector>

namespace Aurora
{

class Light;

namespace Scene
{


void SelectLightsForObject(const BoundingBox& worldBounds, const std::vector<Light*>& allLights,
                            int maxLights, std::vector<Light*>& outLights);

} // namespace Scene
} // namespace Aurora

#endif
