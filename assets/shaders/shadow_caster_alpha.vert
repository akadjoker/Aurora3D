// Alpha-tested variant of shadow_caster.vert - carries UVs through so the
// fragment stage can sample the material's colour texture and discard,
// matching the receiver's own alpha cutout (foliage, fences, ...).
layout(location = 0) in vec3 aPos;
layout(location = 3) in vec2 aUV;
layout(location = 9) in vec4 aBlendWeights;
layout(location = 10) in vec4 aBlendIndices;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;

// GPU skinning - see shadow_caster.vert's own comment on this block.
#define AURORA_MAX_BONES 64
uniform mat4 uBoneMatrices[AURORA_MAX_BONES];
uniform float uUseSkinning;

out vec2 vUV;

void main()
{
    vUV = aUV;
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
