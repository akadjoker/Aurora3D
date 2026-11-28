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

            // Até onde as cascatas se estendem, em unidades de mundo. 0 (o
            // default) usa o far clip da câmara.
            //
            // São duas distâncias diferentes e só por acidente eram a mesma.
            // A câmara vê longe porque tem de desenhar o céu e o fundo; as
            // sombras só interessam onde há geometria perto. No Sponza (cena
            // de 3720 unidades, câmara com far 6000) as cascatas saíam em
            // 1/83/224/873/6000: a última gastava-se inteira em 873->6000,
            // que é céu, e a anterior esticava 224->873 por cima de toda a
            // arcada com um texel enorme. Encolher isto para ~1500 empurra
            // as quatro cascatas para onde a cena está, e o texel encolhe na
            // mesma proporção - mais nitidez e menos acne sem mudar nem a
            // resolução nem o número de cascatas.
            //
            // Além desta distância nada recebe sombra (a amostragem cai fora
            // da última cascata e lê "iluminado"), por isso o valor certo é
            // o alcance a partir do qual uma sombra em falta não se nota.
            void setMaxDistance(float distance) { mMaxDistance = distance < 0.0f ? 0.0f : distance; }
            float getMaxDistance() const { return mMaxDistance; }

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
            float mMaxDistance = 0.0f;
            int mResolution = 2048;
            int mNumCascades = 4;
        };

    }
} // namespace Aurora::Scene

#endif
