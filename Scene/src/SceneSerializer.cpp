#include "Aurora/Scene/SceneSerializer.h"
#include "Aurora/Scene/Scene.h"
#include "Aurora/Scene/GameObject.h"
#include "Aurora/Scene/MeshManager.h"
#include "Aurora/Scene/Components/MeshRenderer.h"
#include "Aurora/Scene/Components/CameraComponent.h"
#include "Aurora/Scene/Components/LightComponent.h"
#include "Aurora/Scene/Components/ShadowVolumeComponent.h"
#include "Aurora/Scene/Components/SkeletalAnimatorComponent.h"
#include "Aurora/Scene/SkeletalMesh.h"
#include "Aurora/Mesh.h"
#include "Aurora/Material.h"
#include "Aurora/FileSystem.h"
#include "Aurora/Log.h"
#include "nlohmann/json.hpp"


using Json = nlohmann::json;

namespace Aurora
{
    namespace Scene
    {

        namespace
        {

            void writeVec3(Json &out, const Vec3 &v)
            {
                out = { v.x, v.y, v.z };
            }

            Vec3 readVec3(const Json &in, const Vec3 &def)
            {
                if (!in.is_array() || in.size() != 3) return def;
                return Vec3(in[0].get<float>(), in[1].get<float>(), in[2].get<float>());
            }

            void writeQuat(Json &out, const Quaternion &q)
            {
                out = { q.x, q.y, q.z, q.w };
            }

            Quaternion readQuat(const Json &in, const Quaternion &def)
            {
                if (!in.is_array() || in.size() != 4) return def;
                return Quaternion(in[0].get<float>(), in[1].get<float>(), in[2].get<float>(), in[3].get<float>());
            }

            // --- Per-component-type (de)serialization. One pair of small
            // functions per type that has state worth persisting; a type
            // with no entry here still round-trips via the generic path
            // below (created, attached, typed correctly), it just starts
            // out with whatever its default constructor gives it. ---

            void writeMeshRenderer(const MeshRenderer *c, Json &out)
            {
                Mesh *mesh = c->getMesh();
                out["mesh"] = mesh ? mesh->getName() : std::string();
                Json mats = Json::array();
                Json litMats = Json::array();
                if (mesh)
                {
                    for (size_t i = 0; i < mesh->getSubMeshes().size(); ++i)
                    {
                        Material *m = c->getMaterial(i);
                        mats.push_back(m ? m->getName() : std::string());
                        Material *lm = c->getLitMaterial(i);
                        litMats.push_back(lm ? lm->getName() : std::string());
                    }
                }
                out["materials"] = mats;
                // Only used by Scene::renderShadowed()'s per-light pass -
                // see MeshRenderer::setLitMaterial(). Empty string entries
                // (the common case for anything not lit+shadowed) round-trip
                // as null, same convention as an unset base material.
                out["lit_materials"] = litMats;
            }

            // Mesh/material references are resolved by name against
            // MeshManager/MaterialManager - same convention Ogre's own
            // .scene format uses (resources are loaded into a resource
            // group first, then referenced by name).
            void readMeshRenderer(MeshRenderer *c, const Json &in)
            {
                std::string meshName = in.value("mesh", std::string());
                if (!meshName.empty())
                {
                    Mesh *mesh = MeshManager::getSingleton().getByName(meshName);
                    if (!mesh)
                        Log::error("SceneSerializer: MeshRenderer references unknown mesh '%s'", meshName.c_str());
                    c->setMesh(mesh);
                }

                if (in.contains("materials") && in["materials"].is_array())
                {
                    size_t i = 0;
                    for (const auto &entry : in["materials"])
                    {
                        std::string matName = entry.get<std::string>();
                        if (!matName.empty())
                        {
                            Material *mat = MaterialManager::getSingleton().getByName(matName);
                            if (!mat)
                                Log::error("SceneSerializer: MeshRenderer references unknown material '%s'", matName.c_str());
                            c->setMaterial(i, mat);
                        }
                        ++i;
                    }
                }

                if (in.contains("lit_materials") && in["lit_materials"].is_array())
                {
                    size_t i = 0;
                    for (const auto &entry : in["lit_materials"])
                    {
                        std::string matName = entry.get<std::string>();
                        if (!matName.empty())
                        {
                            Material *mat = MaterialManager::getSingleton().getByName(matName);
                            if (!mat)
                                Log::error("SceneSerializer: MeshRenderer references unknown lit material '%s'", matName.c_str());
                            c->setLitMaterial(i, mat);
                        }
                        ++i;
                    }
                }
            }

            // Resolved by name against MeshManager (see SkeletalMesh::getName()),
            // same convention as writeMeshRenderer's mesh reference - the raw
            // SkeletalMesh* bind() takes at runtime isn't serializable on its
            // own, only the name that reloads it is. Persists which clip was
            // playing on layer 0 so a saved scene resumes animating rather
            // than freezing on the bind pose.
            void writeSkeletalAnimator(const SkeletalAnimatorComponent *c, Json &out)
            {
                SkeletalMesh *skel = c->getSkeletalMesh();
                out["skeletal_mesh"] = skel ? skel->getName() : std::string();
                out["clip"] = c->getPlayer().layer_clip(0);
            }

            void readSkeletalAnimator(SkeletalAnimatorComponent *c, const Json &in)
            {
                std::string skelName = in.value("skeletal_mesh", std::string());
                if (skelName.empty())
                    return;
                SkeletalMesh *skel = MeshManager::getSingleton().getSkeletalByName(skelName);
                if (!skel)
                {
                    Log::error("SceneSerializer: SkeletalAnimatorComponent references unknown skeletal mesh '%s'", skelName.c_str());
                    return;
                }
                c->bind(skel);
                std::string clip = in.value("clip", std::string());
                if (!clip.empty())
                    c->play(clip);
            }

            void writeCamera(const CameraComponent *c, Json &out)
            {
                out["projection_type"] = (c->getProjectionType() == CameraComponent::PT_PERSPECTIVE) ? "perspective" : "orthographic";
                out["fov"] = c->getFOV();
                out["ortho_height"] = c->getOrthoHeight();
                out["near"] = c->getNearClip();
                out["far"] = c->getFarClip();
            }

            void readCamera(CameraComponent *c, const Json &in)
            {
                std::string proj = in.value("projection_type", std::string("perspective"));
                c->setProjectionType(proj == "orthographic" ? CameraComponent::PT_ORTHOGRAPHIC : CameraComponent::PT_PERSPECTIVE);
                c->setFOV(in.value("fov", c->getFOV()));
                c->setOrthoHeight(in.value("ortho_height", c->getOrthoHeight()));
                c->setNearClip(in.value("near", c->getNearClip()));
                c->setFarClip(in.value("far", c->getFarClip()));
            }

            const char *lightTypeToString(LightType t)
            {
                switch (t)
                {
                    case LT_DIRECTIONAL: return "directional";
                    case LT_SPOT: return "spot";
                    default: return "point";
                }
            }

            LightType lightTypeFromString(const std::string &s)
            {
                if (s == "directional") return LT_DIRECTIONAL;
                if (s == "spot") return LT_SPOT;
                return LT_POINT;
            }

            void writeLight(const LightComponent *c, Json &out)
            {
                const Light &l = c->getLight();
                out["light_type"] = lightTypeToString(l.getType());
                writeVec3(out["diffuse"], l.getDiffuseColour());
                writeVec3(out["specular"], l.getSpecularColour());
                out["range"] = l.getRange();
                out["atten_constant"] = l.getAttenuationConstant();
                out["atten_linear"] = l.getAttenuationLinear();
                out["atten_quadratic"] = l.getAttenuationQuadratic();
                out["spot_inner"] = l.getSpotlightInnerAngle();
                out["spot_outer"] = l.getSpotlightOuterAngle();
                out["visible"] = l.isVisible();
                out["cast_shadows"] = l.getCastShadows();
            }

            void readLight(LightComponent *c, const Json &in)
            {
                Light &l = c->getLight();
                l.setType(lightTypeFromString(in.value("light_type", std::string("point"))));
                Vec3 diffuse = readVec3(in.value("diffuse", Json()), l.getDiffuseColour());
                l.setDiffuseColour(diffuse.x, diffuse.y, diffuse.z);
                Vec3 specular = readVec3(in.value("specular", Json()), l.getSpecularColour());
                l.setSpecularColour(specular.x, specular.y, specular.z);
                l.setAttenuation(
                    in.value("range", l.getRange()),
                    in.value("atten_constant", l.getAttenuationConstant()),
                    in.value("atten_linear", l.getAttenuationLinear()),
                    in.value("atten_quadratic", l.getAttenuationQuadratic()));
                l.setSpotlightAngles(
                    in.value("spot_inner", l.getSpotlightInnerAngle()),
                    in.value("spot_outer", l.getSpotlightOuterAngle()));
                l.setVisible(in.value("visible", l.isVisible()));
                l.setCastShadows(in.value("cast_shadows", l.getCastShadows()));
            }

            void writeComponent(const Component *c, Json &out)
            {
                out["type"] = c->getTypeName();
                Json data = Json::object();
                std::string type = c->getTypeName();

                if (type == MeshRenderer::TypeName())
                    writeMeshRenderer(static_cast<const MeshRenderer *>(c), data);
                else if (type == CameraComponent::TypeName())
                    writeCamera(static_cast<const CameraComponent *>(c), data);
                else if (type == LightComponent::TypeName())
                    writeLight(static_cast<const LightComponent *>(c), data);
                else if (type == SkeletalAnimatorComponent::TypeName())
                    writeSkeletalAnimator(static_cast<const SkeletalAnimatorComponent *>(c), data);

                out["data"] = data;
            }

            // Returns the newly attached Component (already owned by go), or
            // null if 'in' named a type this build has no factory for.
            Component *readComponent(GameObject *go, const Json &in)
            {
                std::string type = in.value("type", std::string());
                Component *c = ComponentTypeRegistry::create(type);
                if (!c)
                {
                    Log::error("SceneSerializer: unknown component type '%s' - skipped", type.c_str());
                    return nullptr;
                }
                go->attachComponent(c);

                Json data = in.value("data", Json::object());
                if (type == MeshRenderer::TypeName())
                    readMeshRenderer(static_cast<MeshRenderer *>(c), data);
                else if (type == CameraComponent::TypeName())
                    readCamera(static_cast<CameraComponent *>(c), data);
                else if (type == LightComponent::TypeName())
                    readLight(static_cast<LightComponent *>(c), data);
                else if (type == SkeletalAnimatorComponent::TypeName())
                    readSkeletalAnimator(static_cast<SkeletalAnimatorComponent *>(c), data);
                else if (type == ShadowVolumeComponent::TypeName())
                    // Nothing to read - edge lists are pure derived geometry,
                    // rebuilt from the sibling MeshRenderer's mesh. Relies on
                    // that MeshRenderer having already been read: components
                    // are read in the same order writeGameObject() wrote
                    // them, i.e. attachment order, and every caster in
                    // practice attaches MeshRenderer before
                    // ShadowVolumeComponent (see ShadowsDemo's makeCaster()).
                    static_cast<ShadowVolumeComponent *>(c)->build();

                return c;
            }

            void writeGameObject(const GameObject *go, Json &out)
            {
                out["name"] = go->getName();
                out["tag"] = go->getTag();
                out["active"] = go->isActive();
                out["visible"] = go->isVisible();
                out["static"] = go->isStatic();

                writeVec3(out["position"], go->getPosition());
                writeQuat(out["rotation"], go->getRotation());
                writeVec3(out["scale"], go->getScale());

                Json components = Json::array();
                for (Component *c : go->getComponents())
                {
                    Json cj;
                    writeComponent(c, cj);
                    components.push_back(cj);
                }
                out["components"] = components;

                Json children = Json::array();
                for (GameObject *child : go->getChildren())
                {
                    Json cj;
                    writeGameObject(child, cj);
                    children.push_back(cj);
                }
                out["children"] = children;
            }

            void readGameObject(Scene &scene, GameObject *parent, const Json &in)
            {
                GameObject *go = scene.create(in.value("name", std::string()), parent);

                go->setTag(in.value("tag", std::string()));
                go->setActive(in.value("active", true));
                go->setVisible(in.value("visible", true));
                go->setStatic(in.value("static", false));

                go->setPosition(readVec3(in.value("position", Json()), go->getPosition()));
                go->setRotation(readQuat(in.value("rotation", Json()), go->getRotation()));
                go->setScale(readVec3(in.value("scale", Json()), go->getScale()));

                if (in.contains("components") && in["components"].is_array())
                    for (const auto &cj : in["components"])
                        readComponent(go, cj);

                if (in.contains("children") && in["children"].is_array())
                    for (const auto &cj : in["children"])
                        readGameObject(scene, go, cj);
            }

        } // namespace

        bool SceneSerializer::save(const Scene &scene, const std::string &path)
        {
            Json root;
            Json objects = Json::array();
            for (GameObject *go : scene.getRootObjects())
            {
                Json oj;
                writeGameObject(go, oj);
                objects.push_back(oj);
            }
            root["objects"] = objects;

            std::string text = root.dump(2);
            if (!FileSystem::getSingleton().writeText(path, text))
            {
                Log::error("SceneSerializer: failed to write '%s'", path.c_str());
                return false;
            }
            return true;
        }

        bool SceneSerializer::load(Scene &scene, const std::string &path)
        {
            std::string text = FileSystem::getSingleton().readText(path);
            if (text.empty())
            {
                Log::error("SceneSerializer: failed to read '%s'", path.c_str());
                return false;
            }

            Json root;
            try
            {
                root = Json::parse(text);
            }
            catch (const std::exception &e)
            {
                Log::error("SceneSerializer: failed to parse '%s': %s", path.c_str(), e.what());
                return false;
            }

            if (!root.contains("objects") || !root["objects"].is_array())
            {
                Log::error("SceneSerializer: '%s' has no 'objects' array", path.c_str());
                return false;
            }

            for (const auto &oj : root["objects"])
                readGameObject(scene, nullptr, oj);

            return true;
        }

    }
} // namespace Aurora::Scene
