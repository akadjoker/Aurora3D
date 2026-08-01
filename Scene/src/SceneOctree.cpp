#include "Aurora/Scene/SceneOctree.h"
#include "Aurora/Scene/GameObject.h"

namespace Aurora
{
namespace Scene
{

namespace
{
// Which child octant an entry's center falls into - always exactly one, no
// ambiguity, matches the bit layout SceneOctreeNode::split() builds
// (bit0=x>=center, bit1=y>=center, bit2=z>=center).
int childIndexFor(const Vec3& point, const Vec3& center)
{
    int idx = 0;
    if (point.x >= center.x) idx |= 1;
    if (point.y >= center.y) idx |= 2;
    if (point.z >= center.z) idx |= 4;
    return idx;
}

void gatherEntries(GameObject* go, std::vector<SceneOctreeEntry>& out)
{
    if (!go->isActive()) return;
    if (go->hasBounds())
        out.push_back(SceneOctreeEntry(go, go->getWorldBounds()));

    for (GameObject* child : go->getChildren())
        gatherEntries(child, out);
}
} // namespace

SceneOctreeNode::~SceneOctreeNode()
{
    for (SceneOctreeNode* c : children) delete c;
}

BoundingBox SceneOctreeNode::looseBounds() const
{
    // Loose octree: each node's effective (query) bounds are 2x its own
    // tight split region, centered the same, overlapping its siblings by
    // half a cell. This is what lets real-world geometry (a long thin
    // object, not neatly sized for its cell) actually subdivide: an entry
    // only needs to be <= a child's TIGHT size to be routed into it,
    // regardless of where within the parent its center falls, because the
    // child's LOOSE region always has enough slack to fully contain it.
    Vec3 c = bounds.center();
    Vec3 size = bounds.max - bounds.min; // tight full size
    return BoundingBox(c - size, c + size);
}

void SceneOctreeNode::split()
{
    if (!isLeaf) return;
    isLeaf = false;
    Vec3 mn = bounds.min, mx = bounds.max, c = bounds.center();

    children[0] = new SceneOctreeNode(BoundingBox(Vec3(mn.x, mn.y, mn.z), Vec3(c.x, c.y, c.z)), depth + 1);
    children[1] = new SceneOctreeNode(BoundingBox(Vec3(c.x, mn.y, mn.z), Vec3(mx.x, c.y, c.z)), depth + 1);
    children[2] = new SceneOctreeNode(BoundingBox(Vec3(mn.x, c.y, mn.z), Vec3(c.x, mx.y, c.z)), depth + 1);
    children[3] = new SceneOctreeNode(BoundingBox(Vec3(c.x, c.y, mn.z), Vec3(mx.x, mx.y, c.z)), depth + 1);
    children[4] = new SceneOctreeNode(BoundingBox(Vec3(mn.x, mn.y, c.z), Vec3(c.x, c.y, mx.z)), depth + 1);
    children[5] = new SceneOctreeNode(BoundingBox(Vec3(c.x, mn.y, c.z), Vec3(mx.x, c.y, mx.z)), depth + 1);
    children[6] = new SceneOctreeNode(BoundingBox(Vec3(mn.x, c.y, c.z), Vec3(c.x, mx.y, mx.z)), depth + 1);
    children[7] = new SceneOctreeNode(BoundingBox(Vec3(c.x, c.y, c.z), Vec3(mx.x, mx.y, mx.z)), depth + 1);
}

SceneOctree::SceneOctree(int maxDepth, int maxEntriesPerNode)
    : mMaxDepth(maxDepth), mMaxEntriesPerNode(maxEntriesPerNode)
{
}

SceneOctree::~SceneOctree() { clear(); }

void SceneOctree::clear()
{
    delete mRoot;
    mRoot = nullptr;
}

void SceneOctree::build(const std::vector<GameObject*>& topLevel)
{
    clear();

    std::vector<SceneOctreeEntry> entries;
    for (GameObject* go : topLevel) gatherEntries(go, entries);
    if (entries.empty()) return;

    BoundingBox worldBounds = entries[0].worldBounds;
    for (size_t i = 1; i < entries.size(); ++i)
        worldBounds.Merge(entries[i].worldBounds);

    // Pad to a cube (same extent on all 3 axes, same center). A flat/wide
    // scene (props scattered on a ground plane, all near the same Y) has a
    // root box far wider in X/Z than in Y; split() halves every axis at
    // once, so Y shrinks below a single entry's own height within 1-2
    // levels and the fit test (entrySize <= childSize on ALL axes) then
    // blocks every entry from ever descending past the root on any axis.
    // Padding keeps every axis shrinking at the same rate.
    {
        Vec3 size = worldBounds.max - worldBounds.min;
        float maxExtent = size.x;
        if (size.y > maxExtent) maxExtent = size.y;
        if (size.z > maxExtent) maxExtent = size.z;
        Vec3 c = worldBounds.center();
        Vec3 half(maxExtent * 0.5f, maxExtent * 0.5f, maxExtent * 0.5f);
        worldBounds = BoundingBox(c - half, c + half);
    }

    mRoot = new SceneOctreeNode(worldBounds, 0);
    for (const SceneOctreeEntry& e : entries)
        insertRecursive(mRoot, e);
}

void SceneOctree::insertRecursive(SceneOctreeNode* node, const SceneOctreeEntry& e)
{
    if (node->isLeaf)
    {
        node->entries.push_back(e);
        if ((int)node->entries.size() > mMaxEntriesPerNode && node->depth < mMaxDepth)
        {
            node->split();
            std::vector<SceneOctreeEntry> ex = std::move(node->entries);
            node->entries.clear();
            for (const SceneOctreeEntry& ent : ex)
                insertRecursive(node, ent); // re-route now that node has children
        }
        return;
    }

    Vec3 c = node->bounds.center();
    int idx = childIndexFor(e.worldBounds.center(), c);
    SceneOctreeNode* child = node->children[idx];
    Vec3 entrySize = e.worldBounds.max - e.worldBounds.min;
    Vec3 childSize = child->bounds.max - child->bounds.min;

    // Fits (loosely) into that one child regardless of where its center
    // lands, as long as it isn't bigger than the child's own tight region.
    if (entrySize.x <= childSize.x && entrySize.y <= childSize.y && entrySize.z <= childSize.z)
    {
        insertRecursive(child, e);
        return;
    }
    // Too big for any single child at this depth - stays at this node.
    node->entries.push_back(e);
}

void SceneOctree::queryFrustum(const Frustum& frustum, std::vector<SceneOctreeEntry>& out) const
{
    queryFrustumRecursive(mRoot, frustum, out);
}

void SceneOctree::queryFrustumRecursive(const SceneOctreeNode* node, const Frustum& frustum, std::vector<SceneOctreeEntry>& out) const
{
    if (!node || !frustum.ContainsBox(node->looseBounds())) return;
    for (const SceneOctreeEntry& e : node->entries)
        out.push_back(e);
    if (!node->isLeaf)
        for (int i = 0; i < 8; ++i)
            queryFrustumRecursive(node->children[i], frustum, out);
}

} // namespace Scene
} // namespace Aurora
