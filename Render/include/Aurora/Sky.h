#ifndef __Aurora_Sky_H__
#define __Aurora_Sky_H__

#include "Aurora/Math.h"
#include <string>

namespace Aurora
{

class RenderSystem;
class Texture;
class Pass;

// The scene's background. Deliberately NOT
// a scene-graph node: a sky has no transform, no bounds, is never culled and
// there is exactly one - making it a GameObject would only invite it to be
// moved, parented or frustum-tested, none of which mean anything here. It's a
// plain object the Scene owns and the renderer draws when enabled.
//
// Every mode is a single fullscreen triangle with the view ray rebuilt from
// the inverse view-projection - no box, dome or plane geometry exists. A
// skyplane would be the one mode needing real geometry, which is why it isn't
// here yet.
class Sky
{
public:
    enum Mode
    {
        SKY_NONE = 0,
        SKY_PROCEDURAL, // sun-driven gradient, no texture (see sky_procedural.frag)
        SKY_BOX,        // cubemap
        SKY_DOME,       // equirectangular 2D map
        SKY_PLANE       // flat cloud layer at a fixed height
    };

    ~Sky();

    // Each of these selects the mode AND enables the sky. setNone() clears it.
    void setProcedural();
    // 'cubeMap' must be a TEX_TYPE_CUBE texture; 'equirect' a plain 2D one.
    // Ownership stays with TextureManager - Sky never frees them.
    void setSkyBox(Texture* cubeMap);
    void setSkyDome(Texture* equirect);
    // height is world Y; tiling is texture repeats per world unit.
    void setSkyPlane(Texture* texture, float height, float tiling = 0.001f);
    void setNone() { mMode = SKY_NONE; }

    Mode getMode() const { return mMode; }

    // Draw order. First is safest - everything else always appears in front of
    // the sky - but every sky pixel is shaded and then painted over. Last
    // depth-tests against the opaque geometry already in the buffer, so
    // hidden sky pixels cost nothing. The sky is a fullscreen triangle at the
    // far plane, so nothing can ever poke through it either way.
    void setDrawFirst(bool drawFirst) { mDrawFirst = drawFirst; }
    bool getDrawFirst() const { return mDrawFirst; }

    // Independent of the mode, so a demo can toggle the sky off and back on
    // without losing which texture/mode it had.
    void setEnabled(bool enabled) { mEnabled = enabled; }
    bool isEnabled() const { return mEnabled; }

    bool isActive() const { return mEnabled && mMode != SKY_NONE; }

    // Draws the background. sunDir points TO the sun (Scene passes the negated
    // sun light direction); ambient is the scene's ambient colour, which sets
    // the procedural sky's night floor so sky and scene lighting agree.
    // No-op unless isActive().
    void render(RenderSystem& rs, const Mat4& view, const Mat4& proj,
                const Vec3& cameraPosition, const Vec3& sunDir, const Vec3& ambient);

    // Drops the owned Pass objects. The GpuPrograms themselves belong to
    // GpuProgramManager, which releases them in its own removeAll().
    void release();

private:
    // Builds the Pass for a mode on first use - a scene that never sets a sky
    // never loads a sky shader.
    Pass* ensurePass(Mode mode);

    Mode mMode = SKY_NONE;
    bool mEnabled = false;
    bool mDrawFirst = true;
    Texture* mTexture = nullptr;
    float mPlaneHeight = 0.0f;
    float mPlaneTiling = 0.001f;

    Pass* mProceduralPass = nullptr;
    Pass* mBoxPass = nullptr;
    Pass* mDomePass = nullptr;
    Pass* mPlanePass = nullptr;
};

} // namespace Aurora

#endif
