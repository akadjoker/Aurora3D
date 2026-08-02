// Depth-only shadow-caster pass: RenderSystem::renderSubMeshWithPass()
// uploads uModel/uView/uProj the same way it does for any normal draw - the
// caller (Scene::updateShadowMaps -> CascadedShadowMap::beginCascade) just
// points uView/uProj at the cascade's light-space matrices instead of the
// main camera's before drawing casters with this material.
layout(location = 0) in vec3 aPos;
layout(location = 9) in vec4 aBlendWeights;
layout(location = 10) in vec4 aBlendIndices;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;

// GPU skinning - see csm_scene.vert's own comment on this block. Without it
// an animated mesh's caster pass draws its bind pose, so the shadow stays
// frozen while the lit mesh itself deforms (RenderSystem::setBonePalette is
// applied for the caster pass too, see Scene::renderShadowCastersRecursive).
#define AURORA_MAX_BONES 64
uniform mat4 uBoneMatrices[AURORA_MAX_BONES];
uniform float uUseSkinning;

void main()
{
    vec3 localPos = aPos;
    if (uUseSkinning > 0.5)
    {
        mat4 skin = aBlendWeights.x * uBoneMatrices[int(aBlendIndices.x)] +
                    aBlendWeights.y * uBoneMatrices[int(aBlendIndices.y)] +
                    aBlendWeights.z * uBoneMatrices[int(aBlendIndices.z)] +
                    aBlendWeights.w * uBoneMatrices[int(aBlendIndices.w)];
        localPos = (skin * vec4(aPos, 1.0)).xyz;
    }
    gl_Position = uProj * uView * uModel * vec4(localPos, 1.0);
}
