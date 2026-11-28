#ifndef __Aurora_Scene_Scene_H__
#define __Aurora_Scene_Scene_H__

#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/Components/CameraComponent.h"
#include "Aurora/Scene/Components/MeshRenderer.h"
#include "Aurora/Scene/Components/MeshBatchComponent.h"
#include "Aurora/Scene/Components/LightComponent.h"
#include "Aurora/Scene/Components/ShadowVolumeComponent.h"
#include "Aurora/Scene/Components/SkeletalAnimatorComponent.h"
#include "Aurora/Scene/SceneOctree.h"
#include "Aurora/RenderQueue.h"
#include "Aurora/Light.h"
#include "Aurora/Sky.h"
#include "Aurora/Scene/SceneShadows.h"
#include <vector>

namespace Aurora
{

    class RenderSystem;
    class BatchRenderer;
    class Mesh;
    class HardwareVertexBuffer;
    class CascadedShadowMap;
    class ImageBasedLighting;

    namespace Scene
    {

 
        class Scene
        {
        public:
            Scene();
            ~Scene();

            GameObject *create(const std::string &name = "", GameObject *parent = nullptr);

 
            void destroy(GameObject *go);

            void setActiveCamera(CameraComponent *cam) { mActiveCamera = cam; }
            CameraComponent *getActiveCamera() const { return mActiveCamera; }

            // Every Scene owns exactly one directional "sun" light plus an
            // ambient colour - direction/colour animate through the same
            // Light API every other light uses (getSunLight().setDirection(...)).
            // render()/updateShadowMaps() read these directly and upload
            // them to whichever program declares uLightDir/uSunColour/
            // uAmbient (see RenderSystem::applyPass) - callers no longer
            // build/pass a light direction or loop over materials calling
            // setNamedConstant("uLightDir", ...) themselves every frame,
            // which is what every demo up to this point was doing.
            Light &getSunLight() { return mSunLight; }
            const Light &getSunLight() const { return mSunLight; }

            // Drives the directional sun through a simple 24-hour arc.
            // 06:00 is sunrise, 12:00 is overhead and 18:00 is sunset.
            // Values >= 24 wrap around; a negative value explicitly disables
            // the sun (and therefore its direct-light and CSM work). Callers
            // can still use getSunLight() directly for fully manual control.
            void setSunHour(float hours);
            float getSunHour() const { return mSunHour; }
            static Vec3 sunDirectionFromHour(float hours);

            // The scene's background (skybox/dome/procedural). render()
            // draws it automatically when enabled, feeding it this scene's own
            // sun direction and ambient colour - so setSunHour() moves the sun
            // in the sky and in the lighting together, with nothing to keep in
            // sync by hand. Not a GameObject; see Sky.h.
            Sky &getSky() { return mSky; }
            const Sky &getSky() const { return mSky; }

            // Cascaded shadow maps. `scene.getShadows().enable()` is the whole
            // setup - render() runs the cascade pass and binds the map around
            // the main pass itself. Materials are unaware: a lit shader always
            // includes shadow_csm.glsl, which returns "fully lit" when no map
            // is bound.
            SceneShadows &getShadows() { return mShadows; }
            const SceneShadows &getShadows() const { return mShadows; }

            // Iluminacao baseada em imagem: um panorama HDR passa a ser a luz
            // indirecta da cena, em vez da cor chapada de setAmbientColour().
            // E o que faz uma superficie em sombra receber cor do ceu por cima
            // e do chao por baixo, e o que impede um metal de ser preto - um
            // metal nao tem difuso, so reflecte o ambiente.
            //
            // O mapa e construido na primeira vez que a cena e desenhada (a
            // conversao precisa do RenderSystem), por isso isto pode ser
            // chamado antes de existir qualquer render.
            //
            // alsoSetSky: usa o mesmo ambiente como skybox, para o que se ve
            // e o que ilumina nao se contradizerem.
            void setEnvironment(const std::string &hdrPath, bool alsoSetSky = true);
            const std::string &getEnvironment() const { return mEnvironmentPath; }
            void setEnvironmentIntensity(float i) { mEnvironmentIntensity = i; }
            float getEnvironmentIntensity() const { return mEnvironmentIntensity; }

            // How the scene is shaded. RM_UNLIT drops lighting and shadows to
            // show flat surface colour - for inspecting an animation or a
            // model without anything else in the way. It is a CONTEXT switch,
            // not an asset change: same mesh, same material, same shader.
            enum RenderMode
            {
                RM_LIT = 0,
                RM_UNLIT
            };
            void setRenderMode(RenderMode mode) { mRenderMode = mode; }
            RenderMode getRenderMode() const { return mRenderMode; }

            // A cor pedida aqui e a do ambiente ao meio-dia. setSunHour()
            // atenua-a e tinge-a conforme a altura do sol, senao a meia-noite
            // a cena ficava com o mesmo ambiente do meio-dia.
            void setAmbientColour(const Vec3 &c);
            const Vec3 &getAmbientColour() const { return mAmbientColour; }

            // Quanto do ambiente acima sobrevive ao IBL - ver
            // RenderSystem::setAmbientFill(). Montar um environment map
            // substitui o ambiente chapado, e num sitio cujo HDR dá quase
            // nada nas direcções que uma zona em sombra vê, essa zona vai a
            // preto sem que o setAmbientColour a possa levantar. Isto é a
            // válvula: 0 (default) mantém o comportamento físico, 1 soma o
            // ambiente inteiro por cima, escalado pelo AO.
            void setAmbientFill(float fill) { mAmbientFill = fill < 0.0f ? 0.0f : fill; }
            float getAmbientFill() const { return mAmbientFill; }

            // Depth-first search over the whole tree (every top-level object
            // and its descendants). Returns the first match, or null.
            GameObject *findByName(const std::string &name) const;
            GameObject *findByTag(const std::string &tag) const;
 
            std::vector<GameObject *> findAllByTag(const std::string &tag) const;

            void update(float dt);

            // Off by default - only worth it once a scene has enough
            // objects that the plain per-frame GameObject walk actually
            // shows up in a profile. Static geometry only: rebuildOctree()
            // snapshots whatever's in the tree right now; moving/adding/
            // removing GameObjects afterward needs another explicit
            // rebuildOctree() call - there's no live tracking.
            void setUseOctree(bool use) { mUseOctree = use; }
            bool getUseOctree() const { return mUseOctree; }
            void rebuildOctree() { mOctree.build(mGameObjects); }

            // Culls against the active camera, fills a RenderQueue and hands
            // it to rs.renderQueue() - whichever RenderPipeline the demo set
            // via rs.setRenderPipeline() (forward/deferred/...) does the
            // actual drawing. The Scene never picks a pipeline itself; that
            // choice belongs to the demo. A camera in reflection mode (see
            // CameraComponent::enableReflection()) is rendered mirrored
            // automatically - render() always just reads the active camera's
            // own getViewMatrix()/getFrustum().
            int render(RenderSystem &rs, float aspect, int *outTotal = nullptr);

 
            void setDebugBatch(BatchRenderer *batch) { mDebugBatch = batch; }
            void setShowGrid(bool show) { mShowGrid = show; }
            bool getShowGrid() const { return mShowGrid; }
            void setGridSize(int slices, float spacing) { mGridSlices = slices; mGridSpacing = spacing; }

            // Draws every octree node's bounds (blue) - lets you see the
            // actual space partitioning. No-op if the octree hasn't been
            // built (see rebuildOctree()), independent of setUseOctree() so
            // you can inspect the tree without culling through it.
            void setShowOctree(bool show) { mShowOctree = show; }
            bool getShowOctree() const { return mShowOctree; }

            // Off by default: GLStateCacheManager already skips redundant
            // glUseProgram calls, so sorting the opaque queue by material ID
            // rarely helps.  Enable it when many distinct shader families
            // (water, shadow, transparent, ...) start interleaving badly.
            void setSortOpaque(bool sort) { mSortOpaque = sort; }
            bool getSortOpaque() const { return mSortOpaque; }

            void renderDebug(float aspect);

            // Extrudes and draws every ShadowVolumeComponent-carrying
            // GameObject's shadow volume toward/away from lightWorldPos,
            // using 'shadowMat' (its vertex shader must read the GPU
            // extrusion convention from ShadowVolume.h - w=1 keep / w=0
            // extrude to infinity, e.g. sv.vert). Pure geometry submission:
            // callers set up stencil/depth/colour state and pick which
            // material to draw the ambient/lit passes with themselves (see
            // the class comment on ShadowVolumeComponent for why that
            // orchestration doesn't belong here). zfail selects which of
            // ShadowEdgeList::buildVolumeGPU()'s two extrusion variants to
            // build (closed volume vs side-walls-only - see that header).
            void renderShadowVolumes(RenderSystem &rs, const Vec3 &lightWorldPos, Material *shadowMat, bool zfail = true);

            // Full stencil-shadow scene render: ambient pass (every
            // MeshRenderer's main material, once) then, per light, shadow
            // volumes into the stencil buffer followed by an additively
            // blended lit pass (every MeshRenderer's getLitMaterial(), where
            // set - see MeshRenderer::setLitMaterial()). Clears colour/
            // depth/stencil and sets proj/view itself; restores stencil
            // test off / depth+colour write on when done. This is the
            // classic multi-pass stencil-shadow technique in one call - a
            // demo just builds the projection (Mat4::PerspectiveInfinite,
            // required for the volumes' infinite extrusion), everything
            // else, including which lights to shadow, lives here. Lights
            // are every active LightComponent found in the tree (same as
            // the normal render() path), not a parameter - a light is a
            // GameObject in the Scene like everything else, and animating
            // one (e.g. an orbiting light) means moving its GameObject,
            // not holding a separate raw Light* alongside the Scene.

            // Which of the three passes actually run. Disabling one is how
            // you tell whose output is wrong when the composite looks
            // broken: AMBIENT alone shows the base (unlit) render, LIT
            // without STENCIL shows full lighting with no shadowing at all,
            // and re-enabling STENCIL shows what the volumes actually
            // masked off.
            enum ShadowPass : uint32_t
            {
                SHADOW_PASS_AMBIENT = 1u << 0,
                SHADOW_PASS_STENCIL = 1u << 1,
                SHADOW_PASS_LIT     = 1u << 2,
                SHADOW_PASS_ALL     = SHADOW_PASS_AMBIENT | SHADOW_PASS_STENCIL | SHADOW_PASS_LIT
            };
            void setShadowPassMask(uint32_t mask) { mShadowPassMask = mask; }
            uint32_t getShadowPassMask() const { return mShadowPassMask; }

            // Per-pass draw counts from the last renderShadowed() call - a
            // pass drawing 0 when it shouldn't be is the fastest way to see
            // which stage dropped its geometry.
            struct ShadowStats
            {
                int lights = 0;
                int ambientDraws = 0;
                int volumeDraws = 0;
                int litDraws = 0;
            };
            const ShadowStats &getShadowStats() const { return mShadowStats; }

            int renderShadowed(RenderSystem &rs, const Mat4 &proj, const Mat4 &view,
                                Material *shadowMat, bool zfail = true);

            // Renders every cascade of csm: computes PSSM split points
            // between the active camera's near/far, fits a
            // FocusedShadowCameraSetup ortho camera per cascade against the
            // scene's shadow-caster bounds (every MeshRenderer submesh whose
            // material has Material::getCastShadows() true), and draws
            // those casters depth-only into csm's array texture layer for
            // that cascade. Uses casterMaterial for any submesh that hasn't
            // set its own MeshRenderer::setShadowCasterMaterial() override -
            // same "caller supplies the shadow material" convention as
            // renderShadowVolumes()/renderShadowed() already use for stencil
            // shadows, rather than Scene owning shader/material creation.
            // Does NOT touch the main camera's proj/view or the colour
            // framebuffer - call this before render(), then call
            // rs.setShadowMap(&csm) once so the main pass's shaders can
            // sample it.
            // Which per-cascade ortho-fit algorithm updateShadowMaps() uses.
            // CSM_FIT_SIMPLE is the confirmed-working default; CSM_FIT_FOCUSED
            // is kept only for comparison (see FocusedShadowCameraSetup.h -
            // its auto-scaled bias causes a visible seam at cascade splits).
            // Ogre-Next's Concentric fit was also tried and dropped entirely -
            // see FocusedShadowCameraSetup.cpp's file header.
            enum ShadowFitMode
            {
                CSM_FIT_SIMPLE = 0,     //   tight frustum-only AABB fit, texel-snapped, zMultiplier Z padding
                CSM_FIT_FOCUSED         // Ogre-Next FocusedShadowCameraSetup - tightest fit, re-fit every frame
            };
            // lightDir comes from getSunLight().getDirection() - no longer a
            // parameter, so animating the sun is just getSunLight().setDirection(...)
            // before this call, same as any other Light.
            // maxDistance: até onde as cascatas se estendem, independente do
            // far clip da câmara. 0 = usar o far clip (o comportamento
            // antigo). Ver SceneShadows::setMaxDistance para o porquê.
            void updateShadowMaps(RenderSystem &rs, CascadedShadowMap &csm,
                                   Material *casterMaterial, float aspect, float lambda = 0.95f,
                                   ShadowFitMode fitMode = CSM_FIT_SIMPLE,
                                   float maxDistance = 0.0f);

            // Top-level GameObjects only (each owns its own children) -
            // SceneSerializer::save() walks this to write the whole tree.
            const std::vector<GameObject *> &getRootObjects() const { return mGameObjects; }

        private:
            void applyPendingRemoves();

            // Syncs each active LightComponent's Light position/direction
            // from its owner's world transform, then collects it into a
            // flat list - used both to populate rs.mLights (see render(),
            // still needed whole for DeferredPipeline's own per-light loop)
            // and as the candidate pool for per-object light selection
            // (queueEntry -> SelectLightsForObject, LightCuller.h) and
            // renderShadowed()'s one-light-at-a-time stencil passes.
            void collectShadowLightsRecursive(GameObject *go, std::vector<Light *> &outLights);

            // Queueing walk (lights are collected separately, up front, in
            // render() - see allLights there - not per-object here, so
            // every object's own light selection sees the whole scene's
            // lights regardless of tree order) - used whenever the octree
            // isn't active, which is the common case.
            void collectAndQueueRecursive(GameObject *go, RenderSystem &rs, const Frustum &frustum,
                                           const std::vector<Light *> &allLights, int &drawn, int &total);
            void queueEntry(GameObject *go, MeshRenderer *mr, const Frustum &frustum,
                             const std::vector<Light *> &allLights, int &drawn);

            // MeshBatchComponent draws are issued directly against
            // RenderSystem (instanced, not through mRenderQueue - see the
            // component's own class comment) and never go through the
            // octree - batches are few by design (that's the whole point),
            // so a plain walk every frame is cheap.
            void renderBatchesRecursive(GameObject *go, RenderSystem &rs, const Frustum &frustum, int &drawn, int &total);
            void renderShadowVolumesRecursive(GameObject *go, RenderSystem &rs, const Vec3 &lightWorldPos, Material *shadowMat, bool zfail);

            // Ambient pass = every MeshRenderer's normal material (getMaterial()).
            // Lit pass = every MeshRenderer's getLitMaterial(), skipped where null.
            // Frustum-culled the same way collectAndQueueRecursive() is.
            void renderShadowedAmbientRecursive(GameObject *go, RenderSystem &rs, const Frustum &frustum, int &drawn);
            void renderShadowedLitRecursive(GameObject *go, RenderSystem &rs, const Frustum &frustum, int &drawn);
            void renderDebugRecursive(GameObject *go);
            void drawOctreeRecursive(const SceneOctreeNode *node);

            // Fase 3 (CSM) helpers - see updateShadowMaps().
            void collectCasterBoundsRecursive(GameObject *go, BoundingBox &outBounds, bool &any);
            void renderShadowCastersRecursive(GameObject *go, RenderSystem &rs, const Frustum &cascadeFrustum,
                                               Material *genericCaster, int &drawn);

            static GameObject *findByNameRecursive(GameObject *go, const std::string &name);
            static GameObject *findByTagRecursive(GameObject *go, const std::string &tag);
            static void findAllByTagRecursive(GameObject *go, const std::string &tag, std::vector<GameObject *> &out);

            std::vector<GameObject *> mGameObjects; // top-level only, owning
            CameraComponent *mActiveCamera = nullptr;
            BatchRenderer *mDebugBatch = nullptr;
            bool mShowGrid = false;
            int mGridSlices = 50;
            float mGridSpacing = 1.0f;
            bool mShowOctree = false;
            bool mSortOpaque = false;

            RenderQueue mRenderQueue;
            std::vector<GameObject *> mPendingRemove;

            bool mUseOctree = false;
            SceneOctree mOctree;

            // Shared, engine-internal dynamic buffer every
            // renderShadowVolumes() call re-uploads into - one caster's
            // volume at a time, never registered with MeshManager (nobody
            // outside Scene ever needs to name or look it up). Lazily
            // created on first use so a Scene with no shadow casters never
            // pays for it.
            Mesh *mShadowVolumeMesh = nullptr;
            SubMesh *mShadowVolumeSubMesh = nullptr;
            HardwareVertexBuffer *mShadowVolumeBuffer = nullptr;
            size_t mShadowVolumeCapacity = 0;
            std::vector<Vec4> mShadowVolumeScratch;

            uint32_t mShadowPassMask = SHADOW_PASS_ALL;
            ShadowStats mShadowStats;
            int mShadowVolumeDrawCount = 0; // accumulated by renderShadowVolumesRecursive

            // See getSunLight()/getAmbientColour(). Default direction/colour
            // match what CSShadowsDemo/SponzaDemo/PowerplantDemo were each
            // hardcoding individually before this existed.
            Light mSunLight{LT_DIRECTIONAL};
            float mSunHour = 12.0f;
            // mAmbientBase e o que o utilizador pediu (ambiente ao meio-dia);
            // mAmbientColour e o valor efectivo depois de aplicada a hora.
            Vec3 mAmbientBase{0.16f, 0.17f, 0.2f};
            Vec3 mAmbientColour{0.16f, 0.17f, 0.2f};
            float mAmbientFill = 0.0f;
            // Ambiente = base * dia, mas nunca zero: mesmo de noite ha luz das
            // estrelas/lua, e a zero as sombras ficavam pretas absolutas.
            void applyAmbientForSun();
            Sky mSky;
            SceneShadows mShadows;
            void buildEnvironment(RenderSystem &rs);
            ImageBasedLighting *mEnvironment = nullptr;
            std::string mEnvironmentPath;
            bool mEnvironmentPending = false;
            bool mEnvironmentToSky = true;
            float mEnvironmentIntensity = 1.0f;
            RenderMode mRenderMode = RM_LIT;
        };

    } // namespace Scene
} // namespace Aurora

#endif
