in vec3 vNormal;
in vec4 vTangent;
in vec2 vUV;

uniform vec3 uAlbedo;
uniform float uMetallic;
uniform float uRoughness;
uniform float uAO;
uniform vec3 uEmissive;
uniform sampler2D uColorTex;
uniform bool uUseColorTex;
uniform sampler2D uNormalTex;
uniform bool uUseNormalTex;
uniform sampler2D uMetallicRoughnessTex;
uniform bool uUseMetallicRoughnessTex;
uniform sampler2D uAOTex;
uniform bool uUseAOTex;
uniform sampler2D uEmissiveTex;
uniform bool uUseEmissiveTex;

// PBR MRT layout:
// 0 = albedo.rgb + metallic
// 1 = world normal.xyz + roughness
// 2 = HDR emissive.rgb + ambient occlusion
layout(location = 0) out vec4 outAlbedo;
layout(location = 1) out vec4 outNormal;
layout(location = 2) out vec4 outMaterial;

void main()
{
    vec3 albedo = uAlbedo;
    if (uUseColorTex) albedo *= texture(uColorTex, vUV).rgb;

    vec3 geomNormal = normalize(vNormal);
    vec3 normal = geomNormal;
    vec3 rawTangent = vTangent.xyz - geomNormal * dot(geomNormal, vTangent.xyz);
    if (uUseNormalTex && dot(rawTangent, rawTangent) > 1e-8)
    {
        vec3 tangent = normalize(rawTangent);
        vec3 bitangent = cross(geomNormal, tangent) * vTangent.w;
        vec3 tangentNormal = texture(uNormalTex, vUV).rgb * 2.0 - 1.0;
        normal = normalize(mat3(tangent, bitangent, geomNormal) * tangentNormal);
    }

    float metallic = uMetallic;
    float roughness = uRoughness;
    if (uUseMetallicRoughnessTex)
    {
        vec3 mr = texture(uMetallicRoughnessTex, vUV).rgb;
        roughness *= mr.g;
        metallic *= mr.b;
    }
    float ao = uAO * (uUseAOTex ? texture(uAOTex, vUV).r : 1.0);
    vec3 emissive = uEmissive *
        (uUseEmissiveTex ? texture(uEmissiveTex, vUV).rgb : vec3(1.0));

    outAlbedo = vec4(albedo, clamp(metallic, 0.0, 1.0));
    outNormal = vec4(normal, clamp(roughness, 0.045, 1.0));
    outMaterial = vec4(max(emissive, vec3(0.0)), clamp(ao, 0.0, 1.0));
}
