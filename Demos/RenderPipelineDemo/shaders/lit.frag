#define MAX_LIGHTS 8
#pragma include "shaders/pbr_brdf.glsl"
#pragma include "shaders/ibl_lighting.glsl"

in vec3 vWorldPos;
in vec3 vNormal;
in vec4 vTangent;
in vec2 vUV;

uniform vec3 uAlbedo;
uniform sampler2D uColorTex;
uniform float uUseColorTex;
uniform sampler2D uNormalTex;
uniform float uUseNormalTex;
uniform sampler2D uMetallicRoughnessTex;
uniform float uUseMetallicRoughnessTex;
uniform sampler2D uAOTex;
uniform float uUseAOTex;
uniform sampler2D uEmissiveTex;
uniform float uUseEmissiveTex;
uniform int uLightCount;
uniform vec3 uLightPosition[MAX_LIGHTS];
uniform vec3 uLightDiffuse[MAX_LIGHTS];
uniform vec4 uLightAttenuation[MAX_LIGHTS]; // range, constant, linear, quadratic
uniform vec3 uCameraPosition;
uniform float uMetallic;
uniform float uRoughness;
uniform float uAO;
uniform vec3 uEmissive;

out vec4 FragColor;

void main()
{
    vec3 geomNormal = normalize(vNormal);
    vec3 N = geomNormal;
    vec3 rawTangent = vTangent.xyz - geomNormal * dot(geomNormal, vTangent.xyz);
    if (uUseNormalTex > 0.5 && dot(rawTangent, rawTangent) > 1e-8)
    {
        vec3 tangent = normalize(rawTangent);
        vec3 bitangent = cross(geomNormal, tangent) * vTangent.w;
        vec3 tangentNormal = texture(uNormalTex, vUV).rgb * 2.0 - 1.0;
        N = normalize(mat3(tangent, bitangent, geomNormal) * tangentNormal);
    }

    vec3 albedo = uAlbedo;
    if (uUseColorTex > 0.5) albedo *= texture(uColorTex, vUV).rgb;
    float metallic = uMetallic;
    float roughness = uRoughness;
    if (uUseMetallicRoughnessTex > 0.5)
    {
        vec3 mr = texture(uMetallicRoughnessTex, vUV).rgb;
        roughness *= mr.g;
        metallic *= mr.b;
    }
    metallic = clamp(metallic, 0.0, 1.0);
    roughness = clamp(roughness, 0.045, 1.0);
    float ao = clamp(uAO * (uUseAOTex > 0.5 ? texture(uAOTex, vUV).r : 1.0), 0.0, 1.0);
    vec3 emissive = max(uEmissive, vec3(0.0)) *
        (uUseEmissiveTex > 0.5 ? texture(uEmissiveTex, vUV).rgb : vec3(1.0));

    vec3 V = normalize(uCameraPosition - vWorldPos);
    vec3 color = (uUseIBL > 0.5 ?
        Aurora_EvaluateIBL(albedo, metallic, roughness, ao, N, V) :
        albedo * 0.04 * ao) + emissive;

    for (int i = 0; i < uLightCount; ++i)
    {
        vec3 toLight = uLightPosition[i] - vWorldPos;
        float dist = length(toLight);
        vec3 L = toLight / max(dist, 0.0001);

        vec4 att = uLightAttenuation[i];
        float atten = 1.0 / max(att.y + att.z * dist + att.w * dist * dist, 0.0001);

        color += Aurora_EvaluateDirectPBR(albedo, metallic, roughness,
                                           N, V, L, uLightDiffuse[i] * atten);
    }

    FragColor = vec4(color, 1.0);
}
