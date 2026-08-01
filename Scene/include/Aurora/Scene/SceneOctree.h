#ifndef __Aurora_Scene_SceneOctree_H__
#define __Aurora_Scene_SceneOctree_H__

#include "Aurora/Math.h"
#include <vector>

namespace Aurora
{
namespace Scene
{

class GameObject;

// Loose octree over GameObject world bounds, for frustum culling scenes with
// many objects without walking the whole GameObject tree every frame.
// Static geometry only: build() indexes whatever's in the tree right now:
// moving/adding/removing GameObjects afterward requires calling build()
// again - there is no live add/remove tracking. Off by default (see
// Scene::setUseOctree()) - only worth the rebuild cost once a scene has
// enough objects that the linear per-frame walk actually shows up in a
// profile.
struct SceneOctreeEntry
{
    GameObject* object;
    BoundingBox worldBounds;

    SceneOctreeEntry(GameObject* obj, const BoundingBox& b) : object(obj), worldBounds(b) {}
};

struct SceneOctreeNode
{
    BoundingBox bounds;
    SceneOctreeNode* children[8] = {};
    std::vector<SceneOctreeEntry> entries;
    int depth = 0;
    bool isLeaf = true;

    SceneOctreeNode(const BoundingBox& b, int d) : bounds(b), depth(d) {}
    ~SceneOctreeNode();
    void split();

    // What queryFrustum() actually tests against - 2x this node's own tight
    // `bounds`, same center, overlapping siblings by half a cell (see
    // SceneOctree.cpp's comment on why). `bounds` alone (drawn by
    // Scene::setShowOctree()) understates what's actually live-culled here.
    BoundingBox looseBounds() const;
};

class SceneOctree
{
public:
    explicit SceneOctree(int maxDepth = 8, int maxEntriesPerNode = 8);
    ~SceneOctree();

    void clear();
    bool empty() const { return mRoot == nullptr; }

    // Walks every top-level GameObject and its descendants, indexing every
    // active GameObject that has local bounds set (see
    // GameObject::setLocalBounds(), which MeshRenderer::setMesh() already
    // does automatically).
    void build(const std::vector<GameObject*>& topLevel);

    // Appends every entry whose containing octree node's bounds pass the
    // frustum test (coarse at the node level - callers still do their own
    // precise per-entry test against entry.worldBounds).
    void queryFrustum(const Frustum& frustum, std::vector<SceneOctreeEntry>& out) const;

    const SceneOctreeNode* getRoot() const { return mRoot; }

private:
    SceneOctreeNode* mRoot = nullptr;
    int mMaxDepth;
    int mMaxEntriesPerNode;

    void insertRecursive(SceneOctreeNode* node, const SceneOctreeEntry& e);
    void queryFrustumRecursive(const SceneOctreeNode* node, const Frustum& frustum, std::vector<SceneOctreeEntry>& out) const;
};

} // namespace Scene
} // namespace Aurora

#endif
