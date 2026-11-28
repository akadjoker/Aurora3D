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
// Shadow slot for THIS light (-1 = casts nothing). Same contract the forward
// path reads per-light out of uLightShadowSlot[].
uniform float uLightShadowSlot;
uniform vec2 uLightSpotCos;     // x=inner cos, y=outer cos
uniform mat4 uView;
uniform vec3 uCameraPosition;
uniform vec3 uAmbientColour;
uniform float uAmbientFill;
uniform float uDebugShowCascades;
uniform vec3 uSunDirection;
uniform float uSunVisible;
uniform float uProceduralSkyEnabled;

#pragma include "shaders/shadow_csm.glsl"
#pragma include "shaders/shadow_local.glsl"
#pragma include "shaders/pbr_brdf.glsl"
#pragma include "shaders/ibl_lighting.glsl"

vec3 Aurora_ProceduralSky(vec3 ray)
{
    vec3 toSun = normalize(-uSunDirection);
    float sunHeight = toSun.y;
    float daylight = smoothstep(-0.08, 0.12, sunHeight) * uSunVisible;
    float skyHeight = clamp(ray.y * 0.5 + 0.5, 0.0, 1.0);
    float horizon = pow(max(0.0, 1.0 - abs(ray.y)), 3.0);
    vec3 night = mix(vec3(0.002, 0.004, 0.012), vec3(0.008, 0.014, 0.035), skyHeight);
    vec3 day = mix(vec3(0.30, 0.16, 0.07), vec3(0.025, 0.12, 0.38), skyHeight);
    vec3 dusk = vec3(0.42, 0.11, 0.025) * horizon *
                (1.0 - smoothstep(0.05, 0.45, abs(sunHeight)));
    vec3 colour = mix(night, day, daylight) + dusk * uSunVisible;

    float alignment = dot(ray, toSun);
    float sunDisc = smoothstep(0.9994, 0.99985, alignment);
    float sunCore = smoothstep(0.99978, 0.99994, alignment);
    float sunRing = max(sunDisc - sunCore, 0.0);
    vec3 sunColour = mix(vec3(1.0, 0.24, 0.055), vec3(1.0, 0.82, 0.58),
                         smoothstep(0.0, 0.45, sunHeight));

    // Preserve the original bright orange ring, but keep the inner disc at
    // lower HDR energy so ACES does not crush its changing colour to white.
    colour += sunColour * (sunRing * 24.0 + sunCore * 4.0) * daylight;
    return colour;
}

void main()
{
    float depth = texture(uDepthTex, vUV).r;
    vec4 clip = vec4(vUV * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec4 worldPos4 = uInvViewProj * clip;
    vec3 worldPos = worldPos4.xyz / worldPos4.w;
    if (depth >= 0.999999)
    {
        vec3 ray = normalize(worldPos - uCameraPosition);
        vec3 background = uProceduralSkyEnabled > 0.5 ?
            Aurora_ProceduralSky(ray) : vec3(0.0);
        FragColor = vec4(background, 1.0);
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
        vec3 indirect = uUseIBL ?
            Aurora_EvaluateIBL(albedo, metallic, roughness, emissiveAO.a, N, V) :
            albedo * uAmbientColour * emissiveAO.a;
        // Piso de luz por cima do IBL - ver RenderSystem::setAmbientFill.
        if (uAmbientFill > 0.0 && uUseIBL)
            indirect += albedo * uAmbientColour * emissiveAO.a * uAmbientFill;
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
    else if (uLightType > 1.5) // spot
    {
        shadow = Aurora_SpotShadow(int(uLightShadowSlot), worldPos);
    }
    else // point
    {
        shadow = Aurora_PointShadow(int(uLightShadowSlot),
                                    uLightPosition - worldPos,
                                    uLightAttenuation.x);
    }

    vec3 direct = Aurora_EvaluateDirectPBR(albedo, metallic, roughness,
                                            N, V, L, uLightColour * atten);
    FragColor = vec4(direct * shadow, 1.0);
}
