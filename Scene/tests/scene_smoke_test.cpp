#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/Components/CameraComponent.h"
#include "Aurora/Scene/Component.h"
#include "Aurora/Log.h"
#include <cstdio>
#include <cmath>

using namespace Aurora;
using namespace Aurora::Scene;

namespace
{

int gFailures = 0;

bool nearlyEqual(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

bool nearlyEqual(const Vec3& a, const Vec3& b, float eps = 1e-3f)
{
    return nearlyEqual(a.x, b.x, eps) && nearlyEqual(a.y, b.y, eps) && nearlyEqual(a.z, b.z, eps);
}

void check(bool cond, const char* what)
{
    if (cond) { std::printf("  ok   %s\n", what); return; }
    std::printf("  FAIL %s\n", what);
    ++gFailures;
}

void checkVec3(const Vec3& got, const Vec3& expected, const char* what)
{
    if (nearlyEqual(got, expected))
    {
        std::printf("  ok   %s = (%.3f, %.3f, %.3f)\n", what, got.x, got.y, got.z);
        return;
    }
    std::printf("  FAIL %s = (%.3f, %.3f, %.3f), expected (%.3f, %.3f, %.3f)\n",
        what, got.x, got.y, got.z, expected.x, expected.y, expected.z);
    ++gFailures;
}

// root -> child (translated) -> grandchild (rotated + scaled)
void testHierarchyAndDirtyFlag()
{
    std::printf("-- hierarchy + dirty flag --\n");

    GameObject root("root");
    GameObject* child = root.createChild("child");
    GameObject* grandchild = child->createChild("grandchild");

    root.setPosition(Vec3(10.0f, 0.0f, 0.0f));
    child->setPosition(Vec3(0.0f, 5.0f, 0.0f));
    grandchild->setPosition(Vec3(0.0f, 0.0f, 2.0f));
    grandchild->setScale(Vec3(2.0f, 2.0f, 2.0f));

    checkVec3(child->getWorldPosition(), Vec3(10.0f, 5.0f, 0.0f), "child world position");
    checkVec3(grandchild->getWorldPosition(), Vec3(10.0f, 5.0f, 2.0f), "grandchild world position");

    // Move the root after reading derived values above - grandchild's cached
    // world position must invalidate and recompute, not silently keep the
    // stale value.
    root.setPosition(Vec3(0.0f, 0.0f, 0.0f));
    checkVec3(grandchild->getWorldPosition(), Vec3(0.0f, 5.0f, 2.0f), "grandchild world position after root moved");

    // Scale on an ancestor must propagate multiplicatively to derived scale.
    child->setScale(Vec3(3.0f, 3.0f, 3.0f));
    checkVec3(grandchild->getWorldScale(), Vec3(6.0f, 6.0f, 6.0f), "grandchild world scale (3 * 2)");
}

void testTransformSpaces()
{
    std::printf("-- TransformSpace --\n");

    GameObject parent("parent");
    parent.setPosition(Vec3(5.0f, 0.0f, 0.0f));
    parent.setRotation(Quaternion::FromAxisAngle(Vec3(0.0f, 1.0f, 0.0f), 1.5707963f)); // +90 deg around Y

    GameObject* child = parent.createChild("child");

    // TS_PARENT: delta added directly to local position, unaffected by parent's rotation.
    child->setPosition(Vec3(0.0f, 0.0f, 0.0f));
    child->translate(Vec3(1.0f, 0.0f, 0.0f), GameObject::TS_PARENT);
    checkVec3(child->getPosition(), Vec3(1.0f, 0.0f, 0.0f), "translate TS_PARENT leaves local position unrotated");

    // TS_WORLD: delta is a world-space offset, so the local delta is parent's
    // inverse rotation applied to it - under this quaternion convention a +X
    // world move under a +90-degree-around-Y parent becomes a +Z local move.
    child->setPosition(Vec3(0.0f, 0.0f, 0.0f));
    child->translate(Vec3(1.0f, 0.0f, 0.0f), GameObject::TS_WORLD);
    checkVec3(child->getPosition(), Vec3(0.0f, 0.0f, 1.0f), "translate TS_WORLD compensates parent rotation");

    // Whatever the local delta ends up being, the whole point of TS_WORLD is
    // that the node's WORLD position moves by exactly the world-space delta
    // given, regardless of parent rotation: (5,0,0) + (1,0,0) = (6,0,0).
    Vec3 worldPosAfter = child->getWorldPosition();
    checkVec3(worldPosAfter, Vec3(6.0f, 0.0f, 0.0f), "TS_WORLD translate lands at the intended world position");
}

void testIdTagActive()
{
    std::printf("-- id / tag / active --\n");

    GameObject a("a"), b("b");
    check(a.getId() != b.getId(), "each object gets a distinct id");
    check(a.getId() != 0, "id is never 0");

    a.setTag("Enemy");
    check(a.getTag() == "Enemy", "tag round-trips");

    GameObject root("root");
    GameObject* child = root.createChild("child");
    int childTicks = 0;
    struct CountingObject : GameObject
    {
        int* counter;
        CountingObject(int* c) : GameObject("counting"), counter(c) {}
        void onUpdate(float) override { (*counter)++; }
    };
    CountingObject* counting = child->createChild<CountingObject>(&childTicks);

    root.update(0.016f);
    check(childTicks == 1, "active subtree ticks on update()");

    child->setActive(false);
    root.update(0.016f);
    check(childTicks == 1, "deactivating a node stops its whole subtree from ticking");

    child->setActive(true);
    root.update(0.016f);
    check(childTicks == 2, "reactivating resumes ticking");
    (void)counting;
}

struct ScriptStub : ComponentBase<ScriptStub>
{
    static const char* TypeName() { return "ScriptStub"; }
    int ticks = 0;
    void onUpdate(float) override { ++ticks; }
};

struct MeshRendererStub : ComponentBase<MeshRendererStub>
{
    static const char* TypeName() { return "MeshRendererStub"; }
    bool attached = false;
    void onAttach() override { attached = true; }
};

void testComponents()
{
    std::printf("-- components --\n");

    GameObject player("player");
    ScriptStub* script = player.addComponent<ScriptStub>();
    MeshRendererStub* renderer = player.addComponent<MeshRendererStub>();

    check(player.getComponents().size() == 2, "a GameObject carries multiple, unrelated component types at once");
    check(renderer->attached, "onAttach() fires when a component is added");
    check(script->getOwner() == &player, "component knows its owner GameObject");

    check(player.getComponent<ScriptStub>() == script, "getComponent<T>() finds the right instance");
    check(player.getComponent<MeshRendererStub>() == renderer, "getComponent<T>() distinguishes types on the same object");

    struct OtherStub : ComponentBase<OtherStub> {};
    check(player.getComponent<OtherStub>() == nullptr, "getComponent<T>() returns null for a type that isn't attached");

    player.update(0.016f);
    check(script->ticks == 1, "component onUpdate() runs through GameObject::update()");

    script->setActive(false);
    player.update(0.016f);
    check(script->ticks == 1, "an inactive component is skipped by update()");
}

void testCameraPerspective()
{
    std::printf("-- CameraComponent perspective --\n");

    GameObject camObj("cam");
    CameraComponent* cam = camObj.addComponent<CameraComponent>();
    cam->setFOV(60.0f);
    cam->setNearClip(0.1f);
    cam->setFarClip(100.0f);
    camObj.setPosition(Vec3(0.0f, 0.0f, 5.0f));

    Mat4 expectedProj = Mat4::Perspective(60.0f, 16.0f / 9.0f, 0.1f, 100.0f);
    Mat4 gotProj = cam->getProjectionMatrix(16.0f / 9.0f);
    bool projOk = true;
    for (int i = 0; i < 16; ++i)
        if (!nearlyEqual(gotProj.x[i], expectedProj.x[i])) projOk = false;
    check(projOk, "getProjectionMatrix() matches Mat4::Perspective with same params");

    Mat4 expectedView = Mat4::Inverse(camObj.getWorldTransform());
    Mat4 gotView = cam->getViewMatrix();
    bool viewOk = true;
    for (int i = 0; i < 16; ++i)
        if (!nearlyEqual(gotView.x[i], expectedView.x[i])) viewOk = false;
    check(viewOk, "getViewMatrix() matches Mat4::Inverse(owner->getWorldTransform())");
}

void testCameraOrtho()
{
    std::printf("-- CameraComponent orthographic --\n");

    GameObject camObj("cam");
    CameraComponent* cam = camObj.addComponent<CameraComponent>();
    cam->setProjectionType(CameraComponent::PT_ORTHOGRAPHIC);
    cam->setOrthoHeight(10.0f);
    cam->setNearClip(-10.0f);
    cam->setFarClip(10.0f);

    float aspect = 1.5f;
    Mat4 expected = Mat4::Ortho(-7.5f, 7.5f, -5.0f, 5.0f, -10.0f, 10.0f);
    Mat4 got = cam->getProjectionMatrix(aspect);
    bool ok = true;
    for (int i = 0; i < 16; ++i)
        if (!nearlyEqual(got.x[i], expected.x[i])) ok = false;
    check(ok, "orthographic getProjectionMatrix() matches Mat4::Ortho with derived half-extents");
}

} // namespace

int main()
{
    testHierarchyAndDirtyFlag();
    testTransformSpaces();
    testIdTagActive();
    testComponents();
    testCameraPerspective();
    testCameraOrtho();

    if (gFailures == 0)
    {
        std::printf("\nSceneSmokeTest: all checks passed\n");
        return 0;
    }
    std::printf("\nSceneSmokeTest: %d check(s) failed\n", gFailures);
    return 1;
}
