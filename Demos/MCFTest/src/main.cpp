// MCFTest - headless console verification of the MCF skeleton/animation
// loader (Scene/src/Loaders/MCFReader) and the ported Skeleton/AnimationClip/
// AnimationPlayer (Render/include/Aurora/Animation) before trusting them in
// a graphical demo. Loads assets/models/robot/{robot.mcs,robot_Walk.mca},
// prints bone hierarchy + a few sampled poses, checks for NaN.
#include "Aurora/Log.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Scene/Animation/Skeleton.h"
#include "Aurora/Scene/Animation/AnimationClip.h"
#include "Aurora/Scene/Animation/AnimationPlayer.h"
#include "Loaders/MCFReader.h"

#include <cstdio>
#include <cmath>
#include <fstream>
#include <sys/stat.h>
#include <vector>

using namespace Aurora;
using namespace Aurora::Scene;

namespace
{
// Minimal std::ifstream-based FileSystem, local to this console-only test -
// no SDL/window/AuroraPlatform dependency needed just to load two files and
// print numbers (the real graphical demo uses SDLFileSystem like every
// other demo; this one exists purely to catch loader bugs fast).
class StdFileSystem : public FileSystem
{
public:
    void addSearchPath(const std::string& path) override { mPaths.push_back(path); }
    const std::vector<std::string>& getSearchPaths() const override { return mPaths; }

protected:
    bool existsOnDisk(const std::string& name) const override
    {
        struct stat st;
        return ::stat(name.c_str(), &st) == 0;
    }
    std::string resolveOnDisk(const std::string& name) const override
    {
        for (const std::string& p : mPaths)
        {
            std::string full = p + "/" + name;
            if (existsOnDisk(full)) return full;
        }
        return existsOnDisk(name) ? name : std::string();
    }
    ByteArray readBinaryOnDisk(const std::string& name) const override
    {
        // Base FileSystem::readBinary() calls this straight with the
        // caller's own relative name (it only resolves() for other
        // purposes) - so this override does its own search-path lookup,
        // same as resolveOnDisk() above.
        std::string full = resolveOnDisk(name);
        if (full.empty()) return ByteArray();
        std::ifstream f(full, std::ios::binary | std::ios::ate);
        if (!f) return ByteArray();
        size_t size = (size_t)f.tellg();
        f.seekg(0);
        ByteArray data(size);
        f.read(reinterpret_cast<char*>(data.data()), (std::streamsize)size);
        return data;
    }
    bool writeBinaryOnDisk(const std::string&, const ByteArray&) const override { return false; }

private:
    std::vector<std::string> mPaths;
};
} // namespace

int main(int, char**)
{
    FileSystem::setImplementation(new StdFileSystem());
    FileSystem::getSingleton().addSearchPath("../assets");

    Skeleton skeleton;
    {
        ByteArray data = FileSystem::getSingleton().readBinary("models/robot/robot.mcs");
        if (data.size() == 0) { Log::error("MCFTest: could not read robot.mcs"); return 1; }
        if (!Scene::ReadMCFSkeleton("robot.mcs", data, &skeleton)) { Log::error("MCFTest: skeleton parse failed"); return 1; }
    }

    std::printf("Skeleton: %d bones\n", skeleton.bone_count());
    for (int i = 0; i < skeleton.bone_count(); ++i)
    {
        const Bone& b = skeleton.bone(i);
        std::printf("  [%2d] '%-16s' parent=%d\n", i, b.name.c_str(), b.parent);
    }

    AnimationClip walkClip;
    {
        ByteArray data = FileSystem::getSingleton().readBinary("models/robot/robot_Walk.mca");
        if (data.size() == 0) { Log::error("MCFTest: could not read robot_Walk.mca"); return 1; }
        if (!Scene::ReadMCFAnimation("robot_Walk.mca", data, &walkClip, skeleton)) { Log::error("MCFTest: clip parse failed"); return 1; }
    }
    std::printf("\nClip '%s': duration=%.3fs, %zu tracks\n",
        walkClip.name().c_str(), walkClip.duration(), walkClip.tracks().size());

    std::vector<AnimationClip*> clips = { &walkClip };
    AnimationPlayer player;
    player.bind(&skeleton, &clips);
    player.play("Walk");

    std::vector<LocalPose> locals((size_t)skeleton.bone_count());
    std::vector<Mat4> globals((size_t)skeleton.bone_count());
    std::vector<Mat4> palette((size_t)skeleton.bone_count());

    bool anyNaN = false;
    const int kSteps = 10;
    for (int step = 0; step < kSteps; ++step)
    {
        float dt = walkClip.duration() / (float)kSteps;
        player.update(dt, locals.data());
        skeleton.evaluate(locals.data(), globals.data(), palette.data());

        // Root bone's world position each step - should move smoothly, no NaN.
        const Mat4& rootG = globals[0];
        float x = rootG.c[3][0], y = rootG.c[3][1], z = rootG.c[3][2];
        bool nan = std::isnan(x) || std::isnan(y) || std::isnan(z);
        anyNaN = anyNaN || nan;
        std::printf("  step %2d (t=%.3f): bone0 world pos = (%.3f, %.3f, %.3f)%s\n",
            step, player.layer_time(0), x, y, z, nan ? "  <-- NaN!" : "");
    }

    std::printf("\n%s\n", anyNaN ? "FAIL: NaN detected" : "OK: no NaN across the whole clip");
    // ReadMCFMesh isn't exercised here - it allocates real GL vertex/index
    // buffers (HardwareVertexBuffer ctor calls glGenBuffers), and this tool
    // has no window/GL context. Verified instead in CSShadowsDemo, which
    // already has one.
    return anyNaN ? 1 : 0;
}
