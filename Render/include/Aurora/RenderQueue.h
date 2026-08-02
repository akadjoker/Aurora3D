
#ifndef __Aurora_RenderQueue_H__
#define __Aurora_RenderQueue_H__

#include "Aurora/Math.h"
#include "Aurora/GpuProgram.h" // AURORA_MAX_LIGHTS
#include <vector>

namespace Aurora
{

class SubMesh;
class Material;
class Light;

struct RenderQueueItem
{
    SubMesh* subMesh;
    Material* material;
    Mat4 worldMatrix;

    // Per-object light selection (see Scene::LightCuller / Fase B) - which
    // of the scene's lights actually matter to THIS item, picked on the
    // CPU before it's queued. RenderPipeline sets these on RenderSystem
    // (clearLights()/addLight()) right before drawing the item, so the
    // item is still drawn exactly once - only the light uniforms feeding
    // that one draw change, no extra draw calls per light.
    Light* lights[AURORA_MAX_LIGHTS] = {};
    int lightCount = 0;

    // GPU skinning palette (see MeshRenderer::setBonePalette) - not owned,
    // just a view onto whichever SkeletalAnimatorComponent computed it this
    // frame. RenderPipeline uploads it (uBoneMatrices[]) right before this
    // item's draw, same per-item-uniform pattern as lights above.
    const Mat4* bonePalette = nullptr;
    int boneCount = 0;
};

class RenderQueue
{
public:
    // lights/lightCount/bonePalette/boneCount are all optional - default
    // (null, 0) matches every existing call site (batches, debug draws, ...)
    // that doesn't do per-object light selection or GPU skinning.
    void addOpaque(SubMesh* subMesh, Material* material, const Mat4& worldMatrix,
                    Light* const* lights = nullptr, int lightCount = 0,
                    const Mat4* bonePalette = nullptr, int boneCount = 0);
    void addTransparent(SubMesh* subMesh, Material* material, const Mat4& worldMatrix,
                         Light* const* lights = nullptr, int lightCount = 0,
                         const Mat4* bonePalette = nullptr, int boneCount = 0);

    // Sorts the transparent bucket back-to-front relative to camPos. Call
    // once per frame, after all adds and before handing off to a pipeline.
    void sortTransparent(const Vec3& camPos);

    // Sorts the opaque bucket by material ID so that items sharing the same
    // material (and therefore the same shader / state) are grouped together,
    // minimizing program and state switches in the pipeline.  Off by default
    // because GLStateCacheManager already skips redundant GL calls.
    void sortOpaque();

    void clear();

    const std::vector<RenderQueueItem>& getOpaque() const { return mOpaque; }
    const std::vector<RenderQueueItem>& getTransparent() const { return mTransparent; }

private:
    std::vector<RenderQueueItem> mOpaque;
    std::vector<RenderQueueItem> mTransparent;
};

} // namespace Aurora

#endif
