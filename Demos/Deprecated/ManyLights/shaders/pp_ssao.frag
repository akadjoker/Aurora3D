
in vec2 vUV;
out vec4 FragColor; // r = raw ambient occlusion [0,1]

#define KERNEL_SIZE 16

uniform sampler2D uDepthTex;
uniform sampler2D uNoiseTex;
uniform mat4 uInvProj;
uniform mat4 uProj;
uniform vec3 uTexelSize;  // .xy
uniform vec3 uNoiseScale; // .xy = screen size / 4 (noise tile size)
uniform vec3 uKernel[KERNEL_SIZE];
uniform float uRadius;
uniform float uBias;

// Reconstructs a view-space position from the depth buffer at 'uv'. No
// G-buffer exists yet (forward-only pipeline), so this doubles as the
// source for a screen-space-derivative normal below.
vec3 viewPosFromDepth(vec2 uv)
{
    float depth = texture(uDepthTex, uv).r * 2.0 - 1.0;
    vec4 clip = vec4(uv * 2.0 - 1.0, depth, 1.0);
    vec4 viewPos = uInvProj * clip;
    return viewPos.xyz / viewPos.w;
}

void main()
{
    vec3 origin = viewPosFromDepth(vUV);

    vec3 dx = viewPosFromDepth(vUV + vec2(uTexelSize.x, 0.0)) - origin;
    vec3 dy = viewPosFromDepth(vUV + vec2(0.0, uTexelSize.y)) - origin;
    vec3 normal = normalize(cross(dx, dy));

    vec3 randomVec = normalize(texture(uNoiseTex, vUV * uNoiseScale.xy).xyz * 2.0 - 1.0);
    vec3 tangent = normalize(randomVec - normal * dot(randomVec, normal));
    vec3 bitangent = cross(normal, tangent);
    mat3 TBN = mat3(tangent, bitangent, normal);

    float occlusion = 0.0;
    for (int i = 0; i < KERNEL_SIZE; ++i)
    {
        vec3 samplePos = origin + (TBN * uKernel[i]) * uRadius;

        vec4 offset = uProj * vec4(samplePos, 1.0);
        offset.xyz /= offset.w;
        offset.xy = offset.xy * 0.5 + 0.5;

        float sampleDepth = viewPosFromDepth(offset.xy).z;

        float rangeCheck = smoothstep(0.0, 1.0, uRadius / max(abs(origin.z - sampleDepth), 0.0001));
        occlusion += (sampleDepth >= samplePos.z + uBias ? 1.0 : 0.0) * rangeCheck;
    }

    float ao = 1.0 - (occlusion / float(KERNEL_SIZE));
    FragColor = vec4(ao, ao, ao, 1.0);
}
