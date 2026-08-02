
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 3) in vec2 aTexCoord;
layout(location = 9) in vec4 aBlendWeights;
layout(location = 10) in vec4 aBlendIndices;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;

// GPU skinning (see RenderSystem::setBonePalette) - uUseSkinning is 0.0 for
// every static submesh (the common case), so the branch below only ever
// runs its skinned path for a submesh whose MeshRenderer got a bone palette
// from a SkeletalAnimatorComponent this frame. Palette matrices are already
// global*inverseBind (Skeleton::evaluate), so blending them directly against
// object-space aPos/aNormal is correct without any extra bind-pose math here.
#define AURORA_MAX_BONES 64
uniform mat4 uBoneMatrices[AURORA_MAX_BONES];
uniform float uUseSkinning;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;
out float vViewDepth;

void main()
{
    vec3 localPos = aPos;
    vec3 localNormal = aNormal;

    if (uUseSkinning > 0.5)
    {
        mat4 skin = aBlendWeights.x * uBoneMatrices[int(aBlendIndices.x)] +
                    aBlendWeights.y * uBoneMatrices[int(aBlendIndices.y)] +
                    aBlendWeights.z * uBoneMatrices[int(aBlendIndices.z)] +
                    aBlendWeights.w * uBoneMatrices[int(aBlendIndices.w)];
        localPos = (skin * vec4(aPos, 1.0)).xyz;
        localNormal = mat3(skin) * aNormal;
    }

    vec4 worldPos = uModel * vec4(localPos, 1.0);
    vWorldPos = worldPos.xyz;
    vNormal = mat3(transpose(inverse(uModel))) * localNormal;
    vUV = aTexCoord;

    vec4 viewPos = uView * worldPos;
    vViewDepth = -viewPos.z;

    gl_Position = uProj * viewPos;
}
