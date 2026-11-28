#include "Aurora/Scene/Scene.h"
#include "Aurora/RenderSystem.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/HardwareBuffer.h"
#include "Aurora/Light.h"
#include "Aurora/Batch.h"
#include "Aurora/Shadow/CascadedShadowMap.h"
#include "Aurora/ImageBasedLighting.h"
#include "Aurora/Texture.h"
#include "Aurora/Shadow/PSSMSplitCalculator.h"
#include "Aurora/Shadow/FocusedShadowCameraSetup.h"
#include "Aurora/Scene/SkeletalMesh.h"
#include "Lighting/LightCuller.h"
#include "Aurora/Log.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace Aurora
{
    namespace Scene
    {

        Scene::Scene()
        {
            setSunHour(mSunHour);
        }

        Vec3 Scene::sunDirectionFromHour(float hours)
        {
            // Same deliberately simple solar arc used by Razor3D: the sun
            // rises on +X, crosses overhead at noon and sets on -X. Light
            // direction is the direction the rays travel, hence the negate.
            constexpr float TwoPi = 6.28318530717958647692f;
            constexpr float HalfPi = 1.57079632679489661923f;
            const float wrappedHour = std::fmod(hours, 24.0f);
            const float angle = (wrappedHour / 24.0f) * TwoPi - HalfPi;
            const float sunHeight = std::sin(angle);
            const float sunX = std::cos(angle);
            return Vec3(-sunX, -sunHeight, -0.3f).normalized();
        }

        void Scene::setSunHour(float hours)
        {
            if (hours < 0.0f)
            {
                mSunHour = -1.0f;
                // Keep the procedural sky in its midnight state while the
                // actual sun disc/direct light is disabled.
                mSunLight.setDirection(sunDirectionFromHour(0.0f));
                mSunLight.setVisible(false);
                applyAmbientForSun();
                return;
            }

            mSunHour = std::fmod(hours, 24.0f);
            const Vec3 dir = sunDirectionFromHour(mSunHour);
            mSunLight.setDirection(dir);

            // Without this the scene stayed fully lit at midnight under a dark
            // sky - the sun kept its full colour and just pointed upward from
            // below the floor. Elevation drives both the intensity and the
            // colour: warm and dim at the horizon, white overhead, off at
            // night. Same curve the sky shader uses (see sky_procedural.frag),
            // so scene and sky agree on what time it is.
            const float sunHeight = -dir.y; // dir points the way light travels
            const float day = Clamp((sunHeight + 0.08f) / 0.33f, 0.0f, 1.0f);
            const float warm = 1.0f - day;
            const float sunR = day * (1.0f + 0.35f * warm);
            const float sunG = day * (1.0f + 0.10f * warm);
            const float sunB = day;
            mSunLight.setDiffuseColour(sunR, sunG, sunB);
            mSunLight.setSpecularColour(sunR, sunG, sunB);

            // Below the horizon the sun contributes nothing; leaving it
            // "visible" would still cost a CSM update every frame.
            mSunLight.setVisible(day > 0.0f);

            applyAmbientForSun();
        }

        void Scene::setAmbientColour(const Vec3 &c)
        {
            mAmbientBase = c;
            applyAmbientForSun();
        }

        void Scene::applyAmbientForSun()
        {
            // O ambiente e luz do ceu, nao do sol: cai com o sol mas nunca a
            // zero (a noite ha lua/estrelas, e a zero as sombras ficavam pretas
            // absolutas em vez de azuis). O piso de 12% e o mesmo valor que a
            // sky procedural usa para o ceu nocturno.
            const float hour = (mSunHour < 0.0f) ? 0.0f : mSunHour;
            const Vec3 dir = sunDirectionFromHour(hour);
            const float sunHeight = -dir.y;
            const float day = Clamp((sunHeight + 0.08f) / 0.33f, 0.0f, 1.0f);
            const float level = 0.12f + 0.88f * day;

            // Ao nascer/por do sol o ceu que ilumina a cena esta laranja de um
            // lado e azul do outro; empurrar o vermelho e cortar o azul da esse
            // ambiente quente sem precisar de sondas.
            const float warm = (1.0f - day) * (day > 0.0f ? 1.0f : 0.0f);
            mAmbientColour = Vec3(mAmbientBase.x * level * (1.0f + 0.30f * warm),
                                  mAmbientBase.y * level * (1.0f + 0.05f * warm),
                                  mAmbientBase.z * level * (1.0f - 0.25f * warm));
        }

        void Scene::setEnvironment(const std::string &hdrPath, bool alsoSetSky)
        {
            // So guardamos o pedido: construir os mapas precisa de um
            // RenderSystem (sao varios passes de render), e nesta altura ainda
            // nao ha nenhum. render() trata disso na primeira passagem.
            mEnvironmentPath = hdrPath;
            mEnvironmentToSky = alsoSetSky;
            mEnvironmentPending = !hdrPath.empty();
            if (hdrPath.empty() && mEnvironment)
            {
                mEnvironment->release();
                delete mEnvironment;
                mEnvironment = nullptr;
            }
        }

        void Scene::buildEnvironment(RenderSystem &rs)
        {
            mEnvironmentPending = false;

            // Pedir um ambiente e pedir tambem um ceu; se a construcao falhar,
            // cair no procedural em vez de ficar sem ceu nenhum. Sem isto, um
            // HDR que nao carrega dava uma cena sem fundo e sem pista do
            // porque - so o clear colour.
            struct SkyFallback
            {
                Sky *sky;
                bool wanted;
                bool ok;
                ~SkyFallback() { if (wanted && !ok) sky->setProcedural(); }
            } skyFallback{&mSky, mEnvironmentToSky, false};

            Texture *hdr = TextureManager::getSingleton().getByName(mEnvironmentPath);
            if (!hdr)
            {
                hdr = TextureManager::getSingleton().createManual(mEnvironmentPath);
                if (!hdr->loadHDRFromFile(mEnvironmentPath))
                {
                    Log::error("Scene: nao consegui ler o ambiente '%s'", mEnvironmentPath.c_str());
                    return;
                }
            }

            ImageBasedLighting *ibl = new ImageBasedLighting();
            if (!ibl->create(rs, hdr))
            {
                Log::error("Scene: falhou a construir o IBL de '%s'", mEnvironmentPath.c_str());
                delete ibl;
                return;
            }

            if (mEnvironment)
            {
                mEnvironment->release();
                delete mEnvironment;
            }
            mEnvironment = ibl;

            // O ceu que se ve passa a ser o ambiente que ilumina - se fossem
            // diferentes, os reflexos contradiziam o fundo.
            if (mEnvironmentToSky && mEnvironment->getEnvironmentMap())
            {
                mSky.setSkyBox(mEnvironment->getEnvironmentMap());
                skyFallback.ok = mSky.isActive();
            }

            Log::info("Scene: ambiente '%s' pronto", mEnvironmentPath.c_str());
        }

        Scene::~Scene()
        {
            if (mEnvironment)
            {
                mEnvironment->release();
                delete mEnvironment;
            }
            for (GameObject *go : mGameObjects)
                delete go;
            delete mShadowVolumeMesh; // owns mShadowVolumeSubMesh, which owns mShadowVolumeBuffer
        }

        GameObject *Scene::create(const std::string &name, GameObject *parent)
        {
            GameObject *go = new GameObject(name);
            if (parent)
                parent->addChild(go);
            else
                mGameObjects.push_back(go);
            return go;
        }

        void Scene::destroy(GameObject *go)
        {
            if (!go || go->isPendingDestroy())
                return;
            go->destroy();
            mPendingRemove.push_back(go);
        }

        void Scene::applyPendingRemoves()
        {
            for (GameObject *go : mPendingRemove)
            {
                // If an ancestor is also pending-destroy, it will delete this whole
                // subtree (GameObject's destructor owns and deletes its children)
                // when we process that ancestor's own entry below. Processing this
                // one too would delete already-freed memory.
                bool ancestorPending = false;
                for (GameObject *p = go->getParent(); p; p = p->getParent())
                {
                    if (p->isPendingDestroy())
                    {
                        ancestorPending = true;
                        break;
                    }
                }
                if (ancestorPending)
                    continue;

                if (GameObject *parent = go->getParent())
                {
                    parent->removeChild(go);
                }
                else
                {
                    auto it = std::find(mGameObjects.begin(), mGameObjects.end(), go);
                    if (it != mGameObjects.end())
                    {
                        *it = mGameObjects.back(); // swap-and-pop: avoids shifting every element after it, unlike erase()
                        mGameObjects.pop_back();
                    }
                }
                delete go;
            }
            mPendingRemove.clear();
        }

        GameObject *Scene::findByName(const std::string &name) const
        {
            for (GameObject *go : mGameObjects)
                if (GameObject *found = findByNameRecursive(go, name))
                    return found;
            return nullptr;
        }

        GameObject *Scene::findByNameRecursive(GameObject *go, const std::string &name)
        {
            if (go->getName() == name)
                return go;
            for (GameObject *child : go->getChildren())
                if (GameObject *found = findByNameRecursive(child, name))
                    return found;
            return nullptr;
        }

        GameObject *Scene::findByTag(const std::string &tag) const
        {
            for (GameObject *go : mGameObjects)
                if (GameObject *found = findByTagRecursive(go, tag))
                    return found;
            return nullptr;
        }

        GameObject *Scene::findByTagRecursive(GameObject *go, const std::string &tag)
        {
            if (go->getTag() == tag)
                return go;
            for (GameObject *child : go->getChildren())
                if (GameObject *found = findByTagRecursive(child, tag))
                    return found;
            return nullptr;
        }

        std::vector<GameObject *> Scene::findAllByTag(const std::string &tag) const
        {
            std::vector<GameObject *> out;
            for (GameObject *go : mGameObjects)
                findAllByTagRecursive(go, tag, out);
            return out;
        }

        void Scene::findAllByTagRecursive(GameObject *go, const std::string &tag, std::vector<GameObject *> &out)
        {
            if (go->getTag() == tag)
                out.push_back(go);
            for (GameObject *child : go->getChildren())
                findAllByTagRecursive(child, tag, out);
        }

        void Scene::update(float dt)
        {
            applyPendingRemoves();
            for (GameObject *go : mGameObjects)
                go->update(dt);
        }

        int Scene::render(RenderSystem &rs, float aspect, int *outTotal)
        {
            applyPendingRemoves();
            rs.setSunLight(&mSunLight);
            rs.setAmbientColour(mAmbientColour);
            rs.setAmbientFill(mAmbientFill);
            rs.setUnlit(mRenderMode == RM_UNLIT);

            // Primeiro frame com um ambiente pedido: construi-lo agora, que ja
            // ha RenderSystem para os passes de conversao.
            if (mEnvironmentPending)
                buildEnvironment(rs);
            rs.setImageBasedLighting(mEnvironment);
            rs.setIBLIntensity(mEnvironmentIntensity);

            // Collected once per frame, regardless of octree/camera state -
            // both queuing paths (octree hits and the plain tree walk) need
            // the same full list to run per-object selection (LightCuller)
            // against, and rs.mLights itself still needs every light too
            // (DeferredPipeline's own per-light loop, and any shader still
            // using the older fixed-index ACT_LIGHT_* auto-constants, both
            // read rs.getLights() directly rather than a per-object subset).
            std::vector<Light *> allLights;
            for (GameObject *go : mGameObjects)
                collectShadowLightsRecursive(go, allLights);
            rs.clearLights();
            for (Light *l : allLights)
                rs.addLight(l);

            int drawn = 0, total = 0;
            if (mActiveCamera)
            {
                // Shadow pass first: it re-points proj/view at each cascade's
                // light camera, so it has to finish before the main view's
                // matrices are set below. Binding the map here (and clearing
                // it after the queue) is what a demo used to do by hand.
                if (mShadows.isEnabled())
                {
                    // The cascade loop binds its own FBO and a shadow-map-sized
                    // viewport, and CascadedShadowMap::endCascade() deliberately
                    // unwinds nothing - it expects the caller to rebind. Since
                    // that caller is now render() rather than the demo, and the
                    // demo already bound and cleared its target before calling
                    // us, we have to put back exactly what it had. Otherwise the
                    // whole main pass draws into the shadow map and the screen
                    // stays empty.
                    RenderTarget *prevTarget = rs.getRenderTarget();
                    int vx = 0, vy = 0, vw = 0, vh = 0;
                    rs.getViewport(vx, vy, vw, vh);

                    mShadows.update(*this, rs, aspect);

                    rs.setRenderTarget(prevTarget);
                    rs.setViewport(vx, vy, vw, vh);
                    rs.setShadowMap(mShadows.getShadowMap());
                }
                else
                {
                    rs.setShadowMap(nullptr);
                }

                const Mat4 proj = mActiveCamera->getProjectionMatrix(aspect);
                const Mat4 view = mActiveCamera->getViewMatrix();
                rs.setProjection(proj);
                rs.setView(view);

                // Background first, with depth test and write off, so the
                // opaque queue simply draws over whatever it didn't cover and
                // the transparent queue (water) still blends against it.
                // Drawing it here rather than between the queues keeps
                // RenderPipeline - which owns opaque/transparent ordering
                // internally - untouched; the cost is one full-screen
                // triangle's worth of overdraw.
                // The sun light points the way the light travels, so the
                // direction TO the sun is its negation.
                // Derived from the view matrix, NOT from the camera's
                // transform: in a reflection pass the view is mirrored across
                // the water plane while the GameObject hasn't moved, and the
                // sky rebuilds its view ray as (farPoint - eye). Feeding it
                // the unmirrored eye against a mirrored matrix bends every
                // ray, which is why the sun never showed up in the water.
                const Vec3 skyEye = view.inverted().getTrans();
                const Vec3 skySunDir = -mSunLight.getDirection();
                const bool skyFirst = mSky.isActive() && mSky.getDrawFirst();
                // Drawn last needs the queue split so the sky lands after the
                // opaque half (which then occludes it) but before the
                // transparent half (water still shows sky behind it).
                const bool skyBetween = mSky.isActive() && !mSky.getDrawFirst() && rs.canSplitQueue();
                // Pipeline can't split (deferred): fall back to drawing first,
                // which is always correct, just less efficient.
                const bool skyFallbackFirst = mSky.isActive() && !mSky.getDrawFirst() && !rs.canSplitQueue();

                if (skyFirst || skyFallbackFirst)
                    mSky.render(rs, view, proj, skyEye, skySunDir, mAmbientColour);

                Frustum frustum = mActiveCamera->getFrustum(aspect);
                mRenderQueue.clear();

                if (mUseOctree && !mOctree.empty())
                {
                    std::vector<SceneOctreeEntry> hits;
                    mOctree.queryFrustum(frustum, hits);
                    total = (int)hits.size();
                    for (const SceneOctreeEntry &e : hits)
                    {
                        // The object may have been deactivated/marked for destroy
                        // since the last rebuildOctree() (the octree itself doesn't
                        // track that - see its class comment). It's still a live
                        // pointer either way since a truly deleted GameObject means
                        // the caller skipped rebuildOctree() after destroy(), which
                        // is a documented misuse, not something to guard against
                        // here.
                        if (!e.object->isActive() || !e.object->isVisible() || e.object->isPendingDestroy())
                            continue;

                        // The octree's node-level test is coarse (loose bounds);
                        // still check the entry's own precise box before drawing.
                        if (frustum.ContainsBox(e.worldBounds))
                        {
                            MeshRenderer *mr = e.object->getComponent<MeshRenderer>();
                            if (mr && mr->isActive() && mr->getMesh())
                                queueEntry(e.object, mr, frustum, allLights, drawn);
                        }
                    }
                }
                else
                {
                    // One walk instead of two: collects lights and queues
                    // visible MeshRenderers together.
                    for (GameObject *go : mGameObjects)
                        collectAndQueueRecursive(go, rs, frustum, allLights, drawn, total);
                }

                mRenderQueue.sortTransparent(mActiveCamera->getOwner()->getWorldPosition());
                if (mSortOpaque)
                    mRenderQueue.sortOpaque();
                if (skyBetween)
                {
                    rs.renderQueueOpaque(mRenderQueue);
                    mSky.render(rs, view, proj, skyEye, skySunDir, mAmbientColour);
                    rs.renderQueueTransparent(mRenderQueue);
                }
                else
                {
                    rs.renderQueue(mRenderQueue);
                }

                for (GameObject *go : mGameObjects)
                    renderBatchesRecursive(go, rs, frustum, drawn, total);
            }
            if (outTotal)
                *outTotal = total;
            return drawn;
        }

        void Scene::collectShadowLightsRecursive(GameObject *go, std::vector<Light *> &outLights)
        {
            if (!go->isActive() || go->isPendingDestroy())
                return;

            LightComponent *lc = go->getComponent<LightComponent>();
            if (lc && lc->isActive())
            {
                Light &light = lc->getLight();
                light.setPosition(go->getWorldPosition());
                light.setDirection(go->getForward());
                outLights.push_back(&light);
            }

            for (GameObject *child : go->getChildren())
                collectShadowLightsRecursive(child, outLights);
        }

        void Scene::collectAndQueueRecursive(GameObject *go, RenderSystem &rs, const Frustum &frustum,
                                              const std::vector<Light *> &allLights, int &drawn, int &total)
        {
            if (!go->isActive() || !go->isVisible() || go->isPendingDestroy())
                return;

            // Lights themselves are collected once, up front, in render()
            // (see allLights there) - not here, so every object's own
            // per-object light selection (queueEntry -> SelectLightsForObject)
            // sees the WHOLE scene's lights regardless of tree order,
            // instead of only whichever lights this same interleaved walk
            // happened to reach before this particular object.

            MeshRenderer *mr = go->getComponent<MeshRenderer>();
            if (mr && mr->isActive() && mr->getMesh())
            {
                ++total;
                bool visible = !go->hasBounds() || frustum.ContainsBox(go->getWorldBounds());
                if (visible)
                    queueEntry(go, mr, frustum, allLights, drawn);
            }

            for (GameObject *child : go->getChildren())
                collectAndQueueRecursive(child, rs, frustum, allLights, drawn, total);
        }

        // Pushes go's MeshRenderer submeshes into mRenderQueue. Caller has already
        // decided go (as a whole - its aggregate bounds) is visible (frustum-
        // tested, active, pending-destroy-checked); this additionally culls
        // each submesh against its own bounds before queuing it, since a
        // single Mesh/GameObject covering a large area (e.g. an entire
        // imported level with one submesh per material) can have plenty of
        // individual pieces well outside the frustum even while the whole
        // mesh's aggregate box isn't - that per-object test alone was
        // letting every submesh through regardless of where it actually
        // sits.
        // 'mr' is the caller's own already-resolved, already-validated
        // (active, has a mesh) MeshRenderer - every call site had to fetch
        // it anyway to decide whether to call queueEntry() at all, so
        // re-fetching it here via another getComponent<MeshRenderer>() hash
        // lookup would just repeat work already done this same frame for
        // this same GameObject.
        void Scene::queueEntry(GameObject *go, MeshRenderer *mr, const Frustum &frustum,
                                const std::vector<Light *> &allLights, int &drawn)
        {
            const Mat4 &world = go->getWorldTransform();
            const std::vector<SubMesh *> &subMeshes = mr->getMesh()->getSubMeshes();

            // Per-object light selection (Fase B - see LightCuller.h): picked
            // once per object (not per submesh - every submesh of the same
            // object shares one light list), against the object's own world
            // bounds, or a huge fallback box for the rare bounds-less object
            // (still lets the always-on directional sun through).
            static const float kHuge = 1.0e8f;
            BoundingBox lightTestBounds = go->hasBounds()
                ? go->getWorldBounds()
                : BoundingBox(go->getWorldPosition() - Vec3(kHuge, kHuge, kHuge),
                               go->getWorldPosition() + Vec3(kHuge, kHuge, kHuge));
            std::vector<Light *> selectedLights;
            SelectLightsForObject(lightTestBounds, allLights, static_cast<int>(AURORA_MAX_LIGHTS), selectedLights);
            Light *const *lightsPtr = selectedLights.empty() ? nullptr : selectedLights.data();
            int lightCount = static_cast<int>(selectedLights.size());

            bool anyQueued = false;
            for (size_t i = 0; i < subMeshes.size(); ++i)
            {
                Material *mat = mr->getMaterial(i);
                if (!mat)
                    continue;

                // Skip the per-submesh test entirely for single-submesh
                // meshes - the caller's own go-level test already covers it
                // exactly (same box), so this would just repeat the same
                // ContainsBox call for nothing.
                if (subMeshes.size() > 1)
                {
                    BoundingBox subWorldBounds = subMeshes[i]->getBoundingBox();
                    subWorldBounds.Transform(world);
                    if (!frustum.ContainsBox(subWorldBounds))
                        continue;
                }

                // A material's first pass having blending enabled is this engine's
                // convention for "transparent" (see RenderQueue.h).
                // fallbackToDefault=true: a plain material only ever defines
                // one, scheme-agnostic technique (SCHEME_DEFAULT) - it
                // shouldn't have to know or care whether forward or deferred
                // is active to be visible at all. Only materials that
                // actually need per-pipeline passes (e.g. a real GBuffer
                // technique) author a SCHEME_FORWARD one explicitly.
                Technique* forwardTechnique = mat->getTechnique(Technique::SCHEME_FORWARD, true);
                if (!forwardTechnique)
                    continue;
                const std::vector<Pass *> &passes = forwardTechnique->getPasses();
                bool transparent = !passes.empty() && passes.front()->getBlendEnabled();
                const Mat4* bonePalette = mr->getBonePalette();
                int boneCount = mr->getBoneCount();
                if (transparent)
                    mRenderQueue.addTransparent(subMeshes[i], mat, world, lightsPtr, lightCount, bonePalette, boneCount);
                else
                    mRenderQueue.addOpaque(subMeshes[i], mat, world, lightsPtr, lightCount, bonePalette, boneCount);
                anyQueued = true;
            }
            if (anyQueued) ++drawn;
        }

        void Scene::renderBatchesRecursive(GameObject *go, RenderSystem &rs, const Frustum &frustum, int &drawn, int &total)
        {
            if (!go->isActive() || go->isPendingDestroy())
                return;

            MeshBatchComponent *mb = go->getComponent<MeshBatchComponent>();
            if (mb && mb->isActive() && mb->getMesh() && mb->getMaterial() && mb->getInstanceBuffer())
            {
                ++total;
                bool visible = !go->hasBounds() || frustum.ContainsBox(go->getWorldBounds());
                if (visible)
                {
                    for (SubMesh *sm : mb->getMesh()->getSubMeshes())
                        rs.renderSubMeshInstanced(sm, mb->getMaterial(), mb->getInstanceBuffer(), mb->getInstanceCount());
                    ++drawn;
                }
            }

            for (GameObject *child : go->getChildren())
                renderBatchesRecursive(child, rs, frustum, drawn, total);
        }

        void Scene::renderShadowVolumes(RenderSystem &rs, const Vec3 &lightWorldPos, Material *shadowMat, bool zfail)
        {
            if (!shadowMat || shadowMat->getTechnique()->getPasses().empty())
                return;

            // Lazily create the shared dynamic buffer every caster's
            // extruded volume gets uploaded into, one at a time - same
            // VET_FLOAT4 (xyz pos, w=keep/extrude) convention sv.vert
            // expects (see ShadowVolume.h). Capacity matches what the
            // original stencil-shadow demo validated as plenty for a
            // single caster's silhouette.
            const size_t kMaxShadowVerts = 65536;
            if (!mShadowVolumeMesh)
            {
                mShadowVolumeMesh = new Mesh("__ShadowVolume");
                mShadowVolumeSubMesh = mShadowVolumeMesh->createSubMesh();
                mShadowVolumeSubMesh->useSharedVertices = false;
                mShadowVolumeSubMesh->vertexData->vertexCount = 0;
                mShadowVolumeSubMesh->vertexData->vertexDeclaration->addElement(0, 0, VET_FLOAT4, VES_POSITION);
                mShadowVolumeBuffer = new HardwareVertexBuffer(sizeof(float) * 4, kMaxShadowVerts, HBU_DYNAMIC);
                mShadowVolumeSubMesh->vertexData->vertexBufferBinding->setBinding(0, mShadowVolumeBuffer);
                mShadowVolumeCapacity = kMaxShadowVerts;
            }

            for (GameObject *go : mGameObjects)
                renderShadowVolumesRecursive(go, rs, lightWorldPos, shadowMat, zfail);
        }

        void Scene::renderShadowVolumesRecursive(GameObject *go, RenderSystem &rs, const Vec3 &lightWorldPos, Material *shadowMat, bool zfail)
        {
            if (!go->isActive() || go->isPendingDestroy())
                return;

            ShadowVolumeComponent *sv = go->getComponent<ShadowVolumeComponent>();
            if (sv && sv->isActive())
            {
                // Edge list positions are in the caster's own model space
                // (see ShadowEdgeList::build()), so the light needs to be
                // there too - transform it by the caster's inverse world
                // matrix, then draw the resulting volume with the caster's
                // world matrix so it lines up with the mesh it's shadowing.
                const Mat4 &world = go->getWorldTransform();
                Vec3 lightLocal = Mat4::Inverse(world) * lightWorldPos;

                Pass *pass = shadowMat->getTechnique()->getPasses()[0];
                pass->getVertexProgramParameters()->setNamedConstant("uLightPos", lightLocal.x, lightLocal.y, lightLocal.z);

                for (size_t i = 0; i < sv->getSubMeshCount(); ++i)
                {
                    int count = sv->getEdgeList(i).buildVolumeGPU(lightLocal, mShadowVolumeScratch, zfail);
                    if (count <= 0 || (size_t)count > mShadowVolumeCapacity)
                        continue;

                    mShadowVolumeBuffer->lock();
                    std::memcpy(mShadowVolumeBuffer->getDataPtr(), mShadowVolumeScratch.data(), count * sizeof(Vec4));
                    mShadowVolumeBuffer->unlock();
                    mShadowVolumeSubMesh->vertexData->vertexCount = (size_t)count;

                    rs.setModel(world);
                    rs.renderSubMesh(mShadowVolumeSubMesh, shadowMat);
                    ++mShadowVolumeDrawCount;
                }
            }

            for (GameObject *child : go->getChildren())
                renderShadowVolumesRecursive(child, rs, lightWorldPos, shadowMat, zfail);
        }

        void Scene::renderShadowedAmbientRecursive(GameObject *go, RenderSystem &rs, const Frustum &frustum, int &drawn)
        {
            if (!go->isActive() || go->isPendingDestroy())
                return;

            MeshRenderer *mr = go->getComponent<MeshRenderer>();
            if (mr && mr->isActive() && mr->getMesh())
            {
                bool visible = !go->hasBounds() || frustum.ContainsBox(go->getWorldBounds());
                if (visible)
                {
                    rs.setModel(go->getWorldTransform());
                    const std::vector<SubMesh *> &subMeshes = mr->getMesh()->getSubMeshes();
                    for (size_t i = 0; i < subMeshes.size(); ++i)
                    {
                        Material *m = mr->getMaterial(i);
                        if (m)
                            rs.renderSubMesh(subMeshes[i], m);
                    }
                    ++drawn;
                }
            }

            for (GameObject *child : go->getChildren())
                renderShadowedAmbientRecursive(child, rs, frustum, drawn);
        }

        void Scene::renderShadowedLitRecursive(GameObject *go, RenderSystem &rs, const Frustum &frustum, int &drawn)
        {
            if (!go->isActive() || go->isPendingDestroy())
                return;

            MeshRenderer *mr = go->getComponent<MeshRenderer>();
            if (mr && mr->isActive() && mr->getMesh())
            {
                bool visible = !go->hasBounds() || frustum.ContainsBox(go->getWorldBounds());
                if (visible)
                {
                    rs.setModel(go->getWorldTransform());
                    const std::vector<SubMesh *> &subMeshes = mr->getMesh()->getSubMeshes();
                    for (size_t i = 0; i < subMeshes.size(); ++i)
                    {
                        Material *m = mr->getLitMaterial(i);
                        if (m)
                        {
                            rs.renderSubMesh(subMeshes[i], m);
                            ++drawn;
                        }
                    }
                }
            }

            for (GameObject *child : go->getChildren())
                renderShadowedLitRecursive(child, rs, frustum, drawn);
        }

        int Scene::renderShadowed(RenderSystem &rs,
                                  const Mat4 &proj,
                                  const Mat4 &view,
                                  Material *shadowMat,
                                  bool zfail)
        {
            applyPendingRemoves();

            rs.setProjection(proj);
            rs.setView(view);

            // Clear color + depth + stencil for the frame.
            rs.setClearStencil(0);
            rs.clear(true, true, true);

            Frustum frustum;
            frustum.build(view, proj);

            std::vector<Light *> lights;
            for (GameObject *go : mGameObjects)
                collectShadowLightsRecursive(go, lights);

            mShadowStats = ShadowStats();
            mShadowStats.lights = (int)lights.size();
            mShadowVolumeDrawCount = 0;

            // -------------------------------------------------------------------------
            // Pass 1: ambient/base scene.
            //
            // This lays down the final scene depth. Shadow-volume rendering later
            // compares its fragments against precisely this depth buffer.
            // -------------------------------------------------------------------------
            int drawn = 0;

            rs.setStencilTest(false);
            rs.setDepthWrite(true);

            if (mShadowPassMask & SHADOW_PASS_AMBIENT)
            {
                rs.setColorWriteEnabled(true);

                for (GameObject *go : mGameObjects)
                    renderShadowedAmbientRecursive(go, rs, frustum, drawn);

                mShadowStats.ambientDraws = drawn;
            }
            else
            {
                // Keep a valid depth buffer even when visually isolating the light pass.
                rs.setColorWriteEnabled(false);

                for (GameObject *go : mGameObjects)
                    renderShadowedAmbientRecursive(go, rs, frustum, drawn);

                rs.setColorWriteEnabled(true);
            }

            // -------------------------------------------------------------------------
            // Pass 2 + 3: one stencil mask and one additive light pass per light.
            // -------------------------------------------------------------------------
            for (Light *light : lights)
            {
                if (!light)
                    continue;

                rs.clearLights();
                rs.addLight(light);

                const bool stencilOn =
                    (mShadowPassMask & SHADOW_PASS_STENCIL) != 0;

                if (stencilOn)
                {
                    // A stencil mask belongs to exactly one light.
                    rs.setClearStencil(0);
                    rs.clear(false, false, true);

                    // Shadow volumes must not modify scene color or its depth.
                    rs.setColorWriteEnabled(false);
                    rs.setDepthWrite(false);
                    rs.setStencilTest(true);

                    // Always let volume fragments reach the depth-test stage.
                    rs.setStencilFunc(CMPF_ALWAYS_PASS, 0, 0xFF);

                    if (zfail)
                    {
                        // Carmack's Reverse / z-fail.
                        //
                        // Volume front face, depth FAIL -> decrement.
                        // Volume back  face, depth FAIL -> increment.
                        //
                        // Requires:
                        // - closed mesh
                        // - light cap
                        // - dark cap
                        // - front AND back volume faces to be rasterized
                        rs.setStencilOp(
                            SF_FRONT,
                            SOP_KEEP,
                            SOP_DECREMENT_WRAP,
                            SOP_KEEP);

                        rs.setStencilOp(
                            SF_BACK,
                            SOP_KEEP,
                            SOP_INCREMENT_WRAP,
                            SOP_KEEP);
                    }
                    else
                    {
                        // Classic z-pass.
                        //
                        // Volume front face, depth PASS -> increment.
                        // Volume back  face, depth PASS -> decrement.
                        //
                        // Only side walls are needed. It fails if the camera or
                        // near plane intersects the shadow volume.
                        rs.setStencilOp(
                            SF_FRONT,
                            SOP_KEEP,
                            SOP_KEEP,
                            SOP_INCREMENT_WRAP);

                        rs.setStencilOp(
                            SF_BACK,
                            SOP_KEEP,
                            SOP_KEEP,
                            SOP_DECREMENT_WRAP);
                    }

                    // CRITICAL:
                    //
                    // renderShadowVolumes()/shadowMat must render both face types.
                    // Do NOT enable back-face culling for this pass.
                    //
                    // If your RenderSystem has something like:
                    //   rs.setCullMode(CULL_NONE);
                    // enable it immediately before this call, then restore CULL_BACK
                    // afterwards.
                    renderShadowVolumes(
                        rs,
                        light->getPosition(),
                        shadowMat,
                        zfail);

                    // Stop modifying stencil. Keep stencil enabled because the lit
                    // pass immediately uses it as its shadow mask.
                    rs.setStencilOp(
                        SF_FRONT_AND_BACK,
                        SOP_KEEP,
                        SOP_KEEP,
                        SOP_KEEP);

                    // Light only pixels not inside this light's shadow volume.
                    rs.setStencilFunc(CMPF_EQUAL, 0, 0xFF);

                    rs.setColorWriteEnabled(true);
                    rs.setDepthWrite(false);
                }
                else
                {
                    // Debug mode: light the entire scene with no stencil rejection.
                    rs.setStencilTest(false);
                    rs.setColorWriteEnabled(true);
                    rs.setDepthWrite(false);
                }

                // ---------------------------------------------------------------------
                // Per-light additive / lit pass.
                // Its material must use depth compare LEQUAL or EQUAL because Pass 1
                // has already stored the nearest surface depth.
                // ---------------------------------------------------------------------
                if (mShadowPassMask & SHADOW_PASS_LIT)
                {
                    int litDrawn = 0;

                    for (GameObject *go : mGameObjects)
                        renderShadowedLitRecursive(
                            go,
                            rs,
                            frustum,
                            litDrawn);

                    mShadowStats.litDraws += litDrawn;
                }

                // Do not leak stencil configuration into the following light.
                rs.setStencilTest(false);
                rs.setStencilOp(
                    SF_FRONT_AND_BACK,
                    SOP_KEEP,
                    SOP_KEEP,
                    SOP_KEEP);
            }

            mShadowStats.volumeDraws = mShadowVolumeDrawCount;

            // Restore expected state for all render paths after renderShadowed().
            rs.clearLights();
            rs.setStencilTest(false);
            rs.setColorWriteEnabled(true);
            rs.setDepthWrite(true);

            return drawn;
        }

        void Scene::collectCasterBoundsRecursive(GameObject *go, BoundingBox &outBounds, bool &any)
        {
            if (!go->isActive() || go->isPendingDestroy())
                return;

            MeshRenderer *mr = go->getComponent<MeshRenderer>();
            if (mr && mr->isActive() && mr->getMesh() && go->hasBounds())
            {
                bool casts = false;
                const std::vector<SubMesh *> &subMeshes = mr->getMesh()->getSubMeshes();
                for (size_t i = 0; i < subMeshes.size(); ++i)
                {
                    Material *mat = mr->getMaterial(i);
                    if (mat && mat->getCastShadows())
                    {
                        casts = true;
                        break;
                    }
                }

                if (casts)
                {
                    const BoundingBox &wb = go->getWorldBounds();
                    if (!any)
                    {
                        outBounds = wb;
                        any = true;
                    }
                    else
                    {
                        outBounds.Merge(wb);
                    }
                }
            }

            for (GameObject *child : go->getChildren())
                collectCasterBoundsRecursive(child, outBounds, any);
        }

        void Scene::renderShadowCastersRecursive(GameObject *go, RenderSystem &rs, const Frustum &cascadeFrustum,
                                                  Material *genericCaster, int &drawn)
        {
            if (!go->isActive() || go->isPendingDestroy())
                return;

            MeshRenderer *mr = go->getComponent<MeshRenderer>();
            if (mr && mr->isActive() && mr->getMesh())
            {
                bool visible = !go->hasBounds() || cascadeFrustum.ContainsBox(go->getWorldBounds());
                if (visible)
                {
                    const Mat4 &world = go->getWorldTransform();
                    const std::vector<SubMesh *> &subMeshes = mr->getMesh()->getSubMeshes();
                    bool multiSub = subMeshes.size() > 1;
                    for (size_t i = 0; i < subMeshes.size(); ++i)
                    {
                        Material *mat = mr->getMaterial(i);
                        if (!mat || !mat->getCastShadows())
                            continue;

                        // Same per-submesh cull as Scene::queueEntry, but here
                        // it matters even more: this runs once per CSM cascade
                        // (see updateShadowMaps' cascade loop below), so a
                        // large multi-submesh mesh (e.g. an imported level with
                        // one submesh per material) drawing every submesh into
                        // every cascade regardless of that cascade's own,
                        // usually much tighter sub-frustum was the single
                        // biggest source of redundant shadow-caster geometry.
                        if (multiSub)
                        {
                            BoundingBox subWorldBounds = subMeshes[i]->getBoundingBox();
                            subWorldBounds.Transform(world);
                            if (!cascadeFrustum.ContainsBox(subWorldBounds))
                                continue;
                        }

                        Material *caster = mr->getShadowCasterMaterial(i);
                        if (!caster) caster = genericCaster;
                        if (!caster) continue;

                        // Same GPU-skinning palette this object's forward
                        // draw uses (SkeletalAnimatorComponent ->
                        // MeshRenderer::setBonePalette) - without this the
                        // caster pass draws bind-pose geometry (raw aPos),
                        // so an animated mesh's shadow stays frozen while the
                        // lit mesh itself deforms correctly.
                        rs.setBonePalette(mr->getBonePalette(), mr->getBoneCount());
                        rs.setModel(world);
                        rs.renderSubMesh(subMeshes[i], caster);
                        ++drawn;
                    }
                }
            }

            for (GameObject *child : go->getChildren())
                renderShadowCastersRecursive(child, rs, cascadeFrustum, genericCaster, drawn);
        }

        void Scene::updateShadowMaps(RenderSystem &rs, CascadedShadowMap &csm,
                                     Material *casterMaterial, float aspect, float lambda,
                                     ShadowFitMode fitMode, float maxDistance)
        {
            if (!mActiveCamera || !mSunLight.isVisible() || !mSunLight.getCastShadows())
                return;

            const Vec3 &lightDir = mSunLight.getDirection();

            applyPendingRemoves();

            Mat4 view = mActiveCamera->getViewMatrix();
            Mat4 proj = mActiveCamera->getProjectionMatrix(aspect);
            float camNear = mActiveCamera->getNearClip();
            float camFar = mActiveCamera->getFarClip();

            // As cascatas cobrem até onde há SOMBRAS, não até onde a câmara
            // vê. Um far clip de 6000 numa cena de 3700 fazia a última
            // cascata gastar 873->6000 em céu vazio e a penúltima esticar
            // 224->873 sobre a geometria toda - texels enormes onde importa.
            // Só encolhe: pedir mais do que a câmara vê não inventa alcance.
            //
            // frustumFar tem de continuar a ser o far clip VERDADEIRO: os
            // cantos do frustum lá em baixo são interpolados entre o plano
            // near e o plano far reais, e a fracção t de cada split é medida
            // nessa mesma recta. Medi-la contra um far encurtado punha cada
            // sub-frustum longe de onde o split realmente cai.
            const float frustumFar = camFar;
            if (maxDistance > 0.0f && maxDistance > camNear && maxDistance < camFar)
                camFar = maxDistance;

            Frustum fullFrustum;
            fullFrustum.build(view, proj);
            Vec3 fullCorners[8];
            for (int i = 0; i < 8; ++i)
                fullCorners[i] = fullFrustum.getCorner(i);

            // One caster AABB for the whole scene, reused by every cascade -
            // FocusedShadowCameraSetup::fit() clips it against each
            // cascade's own sub-frustum internally, same as Ogre-Next's
            // single _calculateCurrentCastersBox() feeding every PSSM split.
            BoundingBox casterBounds;
            bool haveCasters = false;
            for (GameObject *go : mGameObjects)
                collectCasterBoundsRecursive(go, casterBounds, haveCasters);
            if (!haveCasters)
                casterBounds = BoundingBox(Vec3(0, 0, 0), Vec3(0, 0, 0));

            int numCascades = csm.getNumCascades();
            std::vector<float> splits;
            PSSMSplitCalculator::computeSplitPoints(numCascades, camNear, camFar, lambda, splits);
            csm.setSplitDepths(splits.data(), static_cast<int>(splits.size()));

            for (int cascade = 0; cascade < numCascades; ++cascade)
            {
                float t0 = (splits[cascade] - camNear) / (frustumFar - camNear);
                float t1 = (splits[cascade + 1] - camNear) / (frustumFar - camNear);

                Vec3 subCorners[8];
                for (int i = 0; i < 4; ++i)
                {
                    subCorners[i]     = fullCorners[i] + (fullCorners[i + 4] - fullCorners[i]) * t0;
                    subCorners[i + 4] = fullCorners[i] + (fullCorners[i + 4] - fullCorners[i]) * t1;
                }

                // See Scene::ShadowFitMode (Scene.h) - CSM_FIT_FOCUSED is
                // kept only for comparison against the confirmed-working
                // CSM_FIT_SIMPLE default.
                CascadeFitResult fit;
                switch (fitMode)
                {
                    case CSM_FIT_FOCUSED:
                        fit = FocusedShadowCameraSetup::fit(
                            lightDir, subCorners, casterBounds, csm.getResolution(), splits[cascade + 1]);
                        break;
                    case CSM_FIT_SIMPLE:
                    default:
                        fit = FocusedShadowCameraSetup::fitSimple(lightDir, subCorners, csm.getResolution());
                        break;
                }

                csm.beginCascade(rs, cascade, fit);

                rs.setColorWriteEnabled(false);
                rs.setDepthWrite(true);
                rs.setDepthCheck(true);

                Frustum cascadeFrustum;
                cascadeFrustum.build(fit.viewMatrix, fit.projMatrix);

                int drawn = 0;
                for (GameObject *go : mGameObjects)
                    renderShadowCastersRecursive(go, rs, cascadeFrustum, casterMaterial, drawn);
                (void)drawn;

                csm.endCascade(rs);
            }

            rs.setColorWriteEnabled(true);
        }

        void Scene::renderDebug(float aspect)
        {
            if (!mDebugBatch || !mActiveCamera)
                return;

            Mat4 viewProj = mActiveCamera->getProjectionMatrix(aspect) * mActiveCamera->getViewMatrix();
            mDebugBatch->SetProjection(viewProj);

            if (mShowGrid)
                mDebugBatch->DrawWireGrid(0.0f, mGridSlices, mGridSpacing);

            if (mShowOctree && !mOctree.empty())
            {
                mDebugBatch->SetColor((unsigned char)80, (unsigned char)140, (unsigned char)230, (unsigned char)255);
                drawOctreeRecursive(mOctree.getRoot());
            }

            for (GameObject *go : mGameObjects)
                renderDebugRecursive(go);
        }

        void Scene::drawOctreeRecursive(const SceneOctreeNode *node)
        {
            if (!node)
                return;

            // Draws looseBounds(), not the tight split bounds() - looseBounds() is
            // what queryFrustum() actually tests against (see its own comment), so
            // this is the box that determines what's really culled at this node.
            BoundingBox b = node->looseBounds();
            mDebugBatch->DrawWireBox(b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z);

            if (!node->isLeaf)
                for (int i = 0; i < 8; ++i)
                    drawOctreeRecursive(node->children[i]);
        }

        void Scene::renderDebugRecursive(GameObject *go)
        {
            if (!go->isActive() || go->isPendingDestroy())
                return;

            if (go->getFlag(GOF_DEBUG_DRAW_BOUNDS))
            {
                if (go->hasBounds())
                {
                    // Whole-object (merged across every submesh) bounds - green.
                    mDebugBatch->SetColor((unsigned char)90, (unsigned char)200, (unsigned char)90, (unsigned char)255);
                    BoundingBox b = go->getWorldBounds();
                    mDebugBatch->DrawWireBox(b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z);
                }

                if (go->getFlag(GOF_DEBUG_DRAW_SUB_BOUNDS))
                {

                    // Per-submesh bounds - orange, only meaningful (differs from the
                    // merged box) when the mesh has more than one submesh.
                    if (MeshRenderer *mr = go->getComponent<MeshRenderer>())
                    {
                        if (mr->getMesh() && mr->getMesh()->getSubMeshes().size() > 1)
                        {
                            mDebugBatch->SetColor((unsigned char)230, (unsigned char)150, (unsigned char)40, (unsigned char)255);
                            const Mat4 &world = go->getWorldTransform();
                            for (SubMesh *sm : mr->getMesh()->getSubMeshes())
                            {
                                BoundingBox b = BoundingBox::TransformBoundingBox(sm->getBoundingBox(), world);
                                mDebugBatch->DrawWireBox(b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z);
                            }
                        }
                    }
                }
            }

            // Skeleton debug draw (bone lines, yellow) - replaces the
            // hand-rolled per-demo draw CSShadowsDemo used to do (BatchRenderer
            // 3D pass, world transform, bone_count() loop) with one reusable
            // Scene-level path any skinned GameObject can opt into via
            // GOF_DEBUG_DRAW_SKELETON, same flag-driven pattern as
            // GOF_DEBUG_DRAW_BOUNDS above.
            if (go->getFlag(GOF_DEBUG_DRAW_SKELETON))
            {
                if (SkeletalAnimatorComponent *anim = go->getComponent<SkeletalAnimatorComponent>())
                {
                    if (anim->getSkeletalMesh())
                    {
                        const Skeleton &skel = anim->getSkeletalMesh()->getSkeleton();
                        const std::vector<Mat4> &globals = anim->getGlobals();
                        const Mat4 &world = go->getWorldTransform();
                        mDebugBatch->SetColor((unsigned char)255, (unsigned char)220, (unsigned char)80, (unsigned char)255);
                        for (int i = 0; i < skel.bone_count() && i < (int)globals.size(); ++i)
                        {
                            int parent = skel.bone(i).parent;
                            if (parent < 0) continue;
                            Vec4 p0 = world * Vec4(globals[(size_t)i].c[3][0], globals[(size_t)i].c[3][1], globals[(size_t)i].c[3][2], 1.0f);
                            Vec4 p1 = world * Vec4(globals[(size_t)parent].c[3][0], globals[(size_t)parent].c[3][1], globals[(size_t)parent].c[3][2], 1.0f);
                            mDebugBatch->DrawLine3D(p0.x, p0.y, p0.z, p1.x, p1.y, p1.z);
                        }
                    }
                }
            }

            for (GameObject *child : go->getChildren())
                renderDebugRecursive(child);
        }

    } // namespace Scene
} // namespace Aurora
