/** ****************************************************************************
  Aurora RenderQueue - collects renderables for a frame and separates them
  into opaque (any order) and transparent (sorted back-to-front) buckets,
  mirroring Ogre's RENDER_QUEUE_MAIN / _TRANSPARENT split. Filled by whoever
  walks the scene (today: demo code directly; later: SceneManager) and
  consumed by a RenderPipeline.
**************************************************************************** */
#ifndef __Aurora_RenderQueue_H__
#define __Aurora_RenderQueue_H__

#include "Aurora/Math.h"
#include <vector>

namespace Aurora
{

class SubMesh;
class Material;

struct RenderQueueItem
{
    SubMesh* subMesh;
    Material* material;
    Mat4 worldMatrix;
};

class RenderQueue
{
public:
    void addOpaque(SubMesh* subMesh, Material* material, const Mat4& worldMatrix);
    void addTransparent(SubMesh* subMesh, Material* material, const Mat4& worldMatrix);

    // Sorts the transparent bucket back-to-front relative to camPos. Call
    // once per frame, after all adds and before handing off to a pipeline.
    void sortTransparent(const Vec3& camPos);

    void clear();

    const std::vector<RenderQueueItem>& getOpaque() const { return mOpaque; }
    const std::vector<RenderQueueItem>& getTransparent() const { return mTransparent; }

private:
    std::vector<RenderQueueItem> mOpaque;
    std::vector<RenderQueueItem> mTransparent;
};

} // namespace Aurora

#endif
