
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 3) in vec2 aTexCoord;
// Segundo conjunto de UVs - lightmaps tem o seu proprio unwrap, independente
// do tiling da textura base. Zero quando a malha nao o traz, o que e inofensivo
// porque nesse caso tambem nao ha lightmap ligado.
layout(location = 4) in vec2 aTexCoord2;
layout(location = 8) in vec4 aTangent; // xyz tangent, w handedness sign (see MeshManager::generateTangents)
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
uniform mat4 uBoneMatrices[AURORA_MAX_BONES];
uniform bool uUseSkinning;

out vec3 vWorldPos;
out vec3 vNormal;
out vec4 vTangent;
out vec2 vUV;
out vec2 vUV2;
out float vViewDepth;

void main()
{
    vec3 localPos = aPos;
    vec3 localNormal = aNormal;
    vec3 localTangent = aTangent.xyz;

    if (uUseSkinning)
    {
        mat4 skin = aBlendWeights.x * uBoneMatrices[int(aBlendIndices.x)] +
                    aBlendWeights.y * uBoneMatrices[int(aBlendIndices.y)] +
                    aBlendWeights.z * uBoneMatrices[int(aBlendIndices.z)] +
                    aBlendWeights.w * uBoneMatrices[int(aBlendIndices.w)];
        localPos = (skin * vec4(aPos, 1.0)).xyz;
        localNormal = mat3(skin) * aNormal;
        localTangent = mat3(skin) * localTangent;
    }

    vec4 worldPos = uModel * vec4(localPos, 1.0);
    vWorldPos = worldPos.xyz;
    mat3 normalMat = mat3(transpose(inverse(uModel)));
    vNormal = normalMat * localNormal;
    vTangent = vec4(normalMat * localTangent, aTangent.w);
    vUV = aTexCoord;
    vUV2 = aTexCoord2;

    vec4 viewPos = uView * worldPos;
    vViewDepth = -viewPos.z;

    gl_Position = uProj * viewPos;
}
