#ifndef __Aurora_Scene_SceneShadows_H__
#define __Aurora_Scene_SceneShadows_H__

#include <string>

namespace Aurora
{
    class CascadedShadowMap;
    class Material;
    class RenderSystem;

    namespace Scene
    {
        class Scene;

        // Cascaded shadow maps, owned by the Scene the same way Sky is.
        //
        // Nothing here is new rendering work - Scene::updateShadowMaps() and
        // the standard/shadow_caster shaders already existed and were proven
        // by Demos/Deprecated/RenderShadowDemo. What that demo had to do by
        // hand was everything *around* the one real call: create the shadow
        // map, build a caster material, compile the caster programs, bracket
        // the main pass with setShadowMap()/nullptr, and release at shutdown.
        // All of that lives here now, so a demo says only:
        //
        //     scene.getShadows().enable();
        //
        // Note a material never opts into shadows. A lit shader includes
        // shadow_csm.glsl unconditionally; with no shadow map bound
        // uCsmNumCascades is 0 and Aurora_SampleCSM() returns 1.0, so the same
        // material renders correctly with shadows on or off. Skinning works
        // the same way (uUseSkinning, set from whether a bone palette is
        // bound), which is why one shader covers skinned and static, shadowed
        // and unshadowed, with no variants for a material to choose between.
        class SceneShadows
        {
        public:
            // Matches Scene::ShadowFitMode; duplicated here so a caller can
            // set it without reaching into Scene's enum.
            enum FitMode
            {
                FIT_SIMPLE = 0, // tight frustum AABB, texel-snapped - the confirmed-good default
                FIT_FOCUSED     // Ogre-Next FocusedShadowCameraSetup, kept for comparison only
            };

            ~SceneShadows();

            // Allocates the cascade array and the caster material on first
            // call. Safe to call again to change resolution/cascade count.
            bool enable(int resolution = 2048, int numCascades = 4);
            void disable();
            bool isEnabled() const { return mEnabled && mShadowMap != nullptr; }

            void setFitMode(FitMode mode) { mFitMode = mode; }
            FitMode getFitMode() const { return mFitMode; }

            // PSSM split weighting: 1.0 is fully logarithmic, 0.0 fully
            // uniform. The default matches what RenderShadowDemo used.
            void setSplitLambda(float lambda) { mLambda = lambda; }
            float getSplitLambda() const { return mLambda; }

            CascadedShadowMap* getShadowMap() const { return mShadowMap; }

            void release();

        private:
            friend class Scene;
            // Runs the cascade depth passes. Scene::render() calls this before
            // the main view and brackets it with rs.setShadowMap().
            void update(Scene& scene, RenderSystem& rs, float aspect);

            CascadedShadowMap* mShadowMap = nullptr;
            Material* mCasterMaterial = nullptr;
            bool mEnabled = false;
            FitMode mFitMode = FIT_SIMPLE;
            float mLambda = 0.95f;
            int mResolution = 2048;
            int mNumCascades = 4;
        };

    }
} // namespace Aurora::Scene

#endif
