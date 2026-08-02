/** ****************************************************************************
  RenderQueue implementation.
**************************************************************************** */
#include "Aurora/RenderQueue.h"
#include "Aurora/Material.h"
#include <algorithm>

namespace Aurora
{

namespace
{
    RenderQueueItem MakeItem(SubMesh* subMesh, Material* material, const Mat4& worldMatrix,
                              Light* const* lights, int lightCount,
                              const Mat4* bonePalette, int boneCount)
    {
        RenderQueueItem item;
        item.subMesh = subMesh;
        item.material = material;
        item.worldMatrix = worldMatrix;
        item.lightCount = (lightCount < 0) ? 0 : (lightCount > (int)AURORA_MAX_LIGHTS ? (int)AURORA_MAX_LIGHTS : lightCount);
        for (int i = 0; i < item.lightCount; ++i)
            item.lights[i] = lights[i];
        item.bonePalette = bonePalette;
        item.boneCount = boneCount;
        return item;
    }
}

void RenderQueue::addOpaque(SubMesh* subMesh, Material* material, const Mat4& worldMatrix,
                             Light* const* lights, int lightCount,
                             const Mat4* bonePalette, int boneCount)
{
    mOpaque.push_back(MakeItem(subMesh, material, worldMatrix, lights, lightCount, bonePalette, boneCount));
}

void RenderQueue::addTransparent(SubMesh* subMesh, Material* material, const Mat4& worldMatrix,
                                  Light* const* lights, int lightCount,
                                  const Mat4* bonePalette, int boneCount)
{
    mTransparent.push_back(MakeItem(subMesh, material, worldMatrix, lights, lightCount, bonePalette, boneCount));
}

void RenderQueue::sortTransparent(const Vec3& camPos)
{
    std::sort(mTransparent.begin(), mTransparent.end(),
        [&camPos](const RenderQueueItem& a, const RenderQueueItem& b)
        {
            float da = (a.worldMatrix.getTrans() - camPos).length_squared();
            float db = (b.worldMatrix.getTrans() - camPos).length_squared();
            return da > db; // back-to-front: farthest first
        });
}

void RenderQueue::sortOpaque()
{
    std::sort(mOpaque.begin(), mOpaque.end(),
        [](const RenderQueueItem& a, const RenderQueueItem& b)
        {
            return a.material->getId() < b.material->getId();
        });
}

void RenderQueue::clear()
{
    mOpaque.clear();
    mTransparent.clear();
}

} // namespace Aurora
