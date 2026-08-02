#include "LightCuller.h"
#include "Aurora/Light.h"
#include <algorithm>
#include <cmath>

namespace Aurora
{
namespace Scene
{

namespace
{

bool SphereIntersectsBox(const Vec3& center, float radius, const BoundingBox& box)
{
    float distSq = 0.0f;
    if (center.x < box.min.x) { float d = box.min.x - center.x; distSq += d * d; }
    else if (center.x > box.max.x) { float d = center.x - box.max.x; distSq += d * d; }
    if (center.y < box.min.y) { float d = box.min.y - center.y; distSq += d * d; }
    else if (center.y > box.max.y) { float d = center.y - box.max.y; distSq += d * d; }
    if (center.z < box.min.z) { float d = box.min.z - center.z; distSq += d * d; }
    else if (center.z > box.max.z) { float d = center.z - box.max.z; distSq += d * d; }
    return distSq <= radius * radius;
}

struct ScoredLight
{
    Light* light;
    float score; // lower = more important
};

} // namespace

void SelectLightsForObject(const BoundingBox& worldBounds, const std::vector<Light*>& allLights,
                            int maxLights, std::vector<Light*>& outLights)
{
    outLights.clear();
    if (maxLights <= 0)
        return;

 
    for (Light* l : allLights)
    {
        if (!l || !l->isVisible()) continue;
        if (l->getType() == LT_DIRECTIONAL)
        {
            outLights.push_back(l);
            if (static_cast<int>(outLights.size()) >= maxLights)
                return;
        }
    }

    const Vec3 center = (worldBounds.min + worldBounds.max) * 0.5f;

    // Broad-phase: only local lights whose range sphere actually touches
    // this object's box are candidates at all.
    std::vector<ScoredLight> candidates;
    for (Light* l : allLights)
    {
        if (!l || !l->isVisible() || l->getType() == LT_DIRECTIONAL)
            continue;
        float range = l->getRange();
        if (range <= 0.0f)
            continue;
        if (!SphereIntersectsBox(l->getPosition(), range, worldBounds))
            continue;


        float dist = (l->getPosition() - center).length();
        const Vec3& c = l->getDiffuseColour();
        float energy = std::max(c.x, std::max(c.y, c.z));
        float rangeEnergy = std::max(0.01f, range * std::max(0.01f, energy));
        candidates.push_back({l, dist / rangeEnergy});
    }

    std::sort(candidates.begin(), candidates.end(),
        [](const ScoredLight& a, const ScoredLight& b) { return a.score < b.score; });

    int remaining = maxLights - static_cast<int>(outLights.size());
    for (int i = 0; i < static_cast<int>(candidates.size()) && i < remaining; ++i)
        outLights.push_back(candidates[i].light);
}

} // namespace Scene
} // namespace Aurora
