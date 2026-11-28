/** ****************************************************************************
  SceneShadows - see SceneShadows.h for why this exists (ownership, not new
  rendering). The cascade fitting itself is still Scene::updateShadowMaps().
**************************************************************************** */
#include "Aurora/Scene/SceneShadows.h"
#include "Aurora/Scene/Scene.h"
#include "Aurora/Shadow/CascadedShadowMap.h"
#include "Aurora/Material.h"
#include "Aurora/GpuProgram.h"
#include "Aurora/Log.h"

namespace Aurora
{
    namespace Scene
    {

        namespace
        {
            // Depth-only pass. The vertex shader skins when a bone palette is
            // bound (uUseSkinning), so a skinned character casts a correctly
            // posed shadow with no separate caster material.
            const char* kCasterVertexFile = "shaders/shadow_caster.vert";
            const char* kCasterFragmentFile = "shaders/shadow_caster.frag";
            const char* kCasterVsName = "Aurora_ShadowCaster_vs";
            const char* kCasterFsName = "Aurora_ShadowCaster_fs";
            const char* kCasterMaterialName = "Aurora_ShadowCaster";
        }

        SceneShadows::~SceneShadows()
        {
            release();
        }

        void SceneShadows::release()
        {
            if (mShadowMap)
            {
                mShadowMap->release();
                delete mShadowMap;
                mShadowMap = nullptr;
            }
            // mCasterMaterial belongs to MaterialManager, which frees it in
            // its own removeAll() - dropping the pointer is all we may do.
            mCasterMaterial = nullptr;
            mEnabled = false;
        }

        bool SceneShadows::enable(int resolution, int numCascades)
        {
            if (resolution <= 0 || numCascades <= 0)
            {
                Log::error("SceneShadows::enable - invalid resolution=%d cascades=%d", resolution, numCascades);
                return false;
            }

            // Re-enabling with the same settings is a no-op rather than a
            // reallocation, so calling this every frame would be harmless.
            if (mShadowMap && mResolution == resolution && mNumCascades == numCascades)
            {
                mEnabled = true;
                return true;
            }

            if (mShadowMap)
            {
                mShadowMap->release();
                delete mShadowMap;
                mShadowMap = nullptr;
            }

            mShadowMap = new CascadedShadowMap();
            if (!mShadowMap->create(resolution, numCascades))
            {
                Log::error("SceneShadows::enable - CascadedShadowMap::create(%d, %d) failed",
                           resolution, numCascades);
                delete mShadowMap;
                mShadowMap = nullptr;
                mEnabled = false;
                return false;
            }
            mResolution = resolution;
            mNumCascades = numCascades;

            if (!mCasterMaterial)
            {
                MaterialManager& matMgr = MaterialManager::getSingleton();
                mCasterMaterial = matMgr.getByName(kCasterMaterialName);
                if (!mCasterMaterial)
                {
                    GpuProgramManager& gpm = GpuProgramManager::getSingleton();
                    if ((!gpm.getByName(kCasterVsName) &&
                         !gpm.createProgramFromFile(kCasterVsName, kCasterVertexFile, GpuProgram::VERTEX_PROGRAM)) ||
                        (!gpm.getByName(kCasterFsName) &&
                         !gpm.createProgramFromFile(kCasterFsName, kCasterFragmentFile, GpuProgram::FRAGMENT_PROGRAM)))
                    {
                        Log::error("SceneShadows::enable - could not build the shadow caster programs");
                        release();
                        return false;
                    }

                    mCasterMaterial = matMgr.create(kCasterMaterialName);
                    Pass* pass = mCasterMaterial->createTechnique()->createPass();
                    pass->setVertexProgram(kCasterVsName);
                    pass->setFragmentProgram(kCasterFsName);
                    pass->setDepthWrite(true);
                    pass->setDepthCheck(true);
                    // Front-face culling during the depth pass pushes the
                    // stored depth to the back faces, which is the cheapest
                    // way to keep flat surfaces from self-shadowing.
                    pass->setCullingMode(CULL_CLOCKWISE);
                }
            }

            mEnabled = true;
            return true;
        }

        void SceneShadows::disable()
        {
            mEnabled = false;
        }

        void SceneShadows::update(Scene& scene, RenderSystem& rs, float aspect)
        {
            if (!isEnabled() || !mCasterMaterial) return;
            scene.updateShadowMaps(rs, *mShadowMap, mCasterMaterial, aspect, mLambda,
                                    mFitMode == FIT_FOCUSED ? Scene::CSM_FIT_FOCUSED
                                                            : Scene::CSM_FIT_SIMPLE,
                                    mMaxDistance);
        }

    }
} // namespace Aurora::Scene
