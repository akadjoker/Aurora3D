/** ****************************************************************************
  RenderQueue implementation.
**************************************************************************** */
#include "Aurora/RenderQueue.h"
#include "Aurora/Material.h"
#include <algorithm>

namespace Aurora
{

void RenderQueue::addOpaque(SubMesh* subMesh, Material* material, const Mat4& worldMatrix)
{
    mOpaque.push_back({subMesh, material, worldMatrix});
}

void RenderQueue::addTransparent(SubMesh* subMesh, Material* material, const Mat4& worldMatrix)
{
    mTransparent.push_back({subMesh, material, worldMatrix});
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
