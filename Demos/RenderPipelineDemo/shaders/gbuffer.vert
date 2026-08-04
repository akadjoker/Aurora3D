layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 9) in vec4 aBlendWeights;
layout(location = 10) in vec4 aBlendIndices;

uniform mat4 uProj;
uniform mat4 uView;
uniform mat4 uModel;

#define AURORA_MAX_BONES 90
uniform mat4 uBoneMatrices[AURORA_MAX_BONES];
uniform float uUseSkinning;

out vec3 vNormal;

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

    vNormal = mat3(transpose(inverse(uModel))) * localNormal;
    gl_Position = uProj * uView * uModel * vec4(localPos, 1.0);
}
