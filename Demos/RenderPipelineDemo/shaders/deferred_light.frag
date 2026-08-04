in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uAlbedoTex;
uniform sampler2D uNormalTex;
uniform sampler2D uDepthTex;
uniform sampler2D uMaterialTex;
uniform mat4 uInvViewProj;

uniform vec3 uLightPosition;  // world space (direction, negated, for LT_DIRECTIONAL)
uniform vec3 uLightDirection; // world space, normalized - meaningful for spot/directional
uniform vec3 uLightColour;
uniform vec4 uLightAttenuation; // range, constant, linear, quadratic
uniform float uLightType;       // 0=point, 1=directional, 2=spot - matches Light.h's LightType
uniform vec2 uLightSpotCos;     // x=inner cos, y=outer cos
uniform mat4 uView;
uniform vec3 uCameraPosition;
uniform vec3 uAmbientColour;
uniform float uDebugShowCascades;

#pragma include "shaders/shadow_csm.glsl"
#pragma include "shaders/pbr_brdf.glsl"
#pragma include "shaders/ibl_lighting.glsl"

void main()
{
    float depth = texture(uDepthTex, vUV).r;
    vec4 clip = vec4(vUV * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec4 worldPos4 = uInvViewProj * clip;
    vec3 worldPos = worldPos4.xyz / worldPos4.w;
    if (depth >= 0.999999)
    {
        vec3 ray = normalize(worldPos - uCameraPosition);
        FragColor = vec4(uUseIBL > 0.5 ? texture(uEnvironmentMap, ray).rgb : vec3(0.0), 1.0);
        return;
    }

    vec4 albedoMetallic = texture(uAlbedoTex, vUV);
    vec4 normalRoughness = texture(uNormalTex, vUV);
    vec4 emissiveAO = texture(uMaterialTex, vUV);
    vec3 albedo = albedoMetallic.rgb;
    float metallic = albedoMetallic.a;
    vec3 N = normalize(normalRoughness.rgb);
    float roughness = normalRoughness.a;
    vec3 V = normalize(uCameraPosition - worldPos);

    if (uDebugShowCascades > 0.5)
    {
        if (uLightType > 0.5 && uLightType < 1.5)
        {
            float viewDepth = -(uView * vec4(worldPos, 1.0)).z;
            FragColor = vec4(Aurora_CascadeDebugColour(Aurora_SelectCascade(viewDepth)), 1.0);
        }
        else
            FragColor = vec4(0.0);
        return;
    }

    if (uLightType < -0.5)
    {
        vec3 indirect = uUseIBL > 0.5 ?
            Aurora_EvaluateIBL(albedo, metallic, roughness, emissiveAO.a, N, V) :
            albedo * uAmbientColour * emissiveAO.a;
        FragColor = vec4(indirect + emissiveAO.rgb, 1.0);
        return;
    }

    vec3 L;
    float atten = 1.0;
    if (uLightType > 0.5 && uLightType < 1.5)
    {
        // Directional: uLightPosition already holds -direction (see
        // RenderPipeline.cpp's DeferredPipeline::render).
        L = normalize(uLightPosition);
    }
    else
    {
        vec3 toLight = uLightPosition - worldPos;
        float dist = length(toLight);
        L = toLight / max(dist, 0.0001);
        atten = 1.0 / max(uLightAttenuation.y + uLightAttenuation.z * dist + uLightAttenuation.w * dist * dist, 0.0001);
        if (uLightAttenuation.x > 0.0)
            atten *= clamp(1.0 - (dist / uLightAttenuation.x), 0.0, 1.0);

        if (uLightType > 1.5) // spot
        {
            float cosAngle = dot(-L, normalize(uLightDirection));
            atten *= smoothstep(uLightSpotCos.y, uLightSpotCos.x, cosAngle);
        }
    }

    float shadow = 1.0;
    if (uLightType > 0.5 && uLightType < 1.5)
    {
        float viewDepth = -(uView * vec4(worldPos, 1.0)).z;
        shadow = Aurora_SampleCSM(worldPos, N, uLightDirection, viewDepth);
    }

    vec3 direct = Aurora_EvaluateDirectPBR(albedo, metallic, roughness,
                                            N, V, L, uLightColour * atten);
    FragColor = vec4(direct * shadow, 1.0);
}
