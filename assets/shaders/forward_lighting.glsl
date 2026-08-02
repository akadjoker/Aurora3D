// Shared multi-light chunk, pulled in via:
//   #pragma include "shaders/forward_lighting.glsl"
// Uniforms are uploaded automatically by RenderSystem::applyPass() for any
// program that declares them (direct getUniformLocation() + conditional
// upload, same pattern as shadow_csm.glsl's uCsm* uniforms - see
// RenderSystem.cpp's light loop) whenever RenderSystem::mLights is
// non-empty. For the forward path, mLights is swapped to just THIS draw's
// pre-selected lights right before the draw (Scene::queueEntry ->
// LightCuller.h's SelectLightsForObject, applied by ForwardPipeline -
// see RenderPipeline.cpp's ApplyItemLights) - so uLightCount here is "how
// many lights matter to this object" (up to AURORA_MAX_LIGHTS=8), not
// necessarily every light in the scene.
//
// LT_POINT=0, LT_DIRECTIONAL=1, LT_SPOT=2 - must match Light.h's LightType.

#define AURORA_MAX_LIGHTS 8
#define AURORA_LIGHT_POINT 0.0
#define AURORA_LIGHT_DIRECTIONAL 1.0
#define AURORA_LIGHT_SPOT 2.0

uniform vec3 uLightPosition[AURORA_MAX_LIGHTS];   // world space (direction, negated, for directional)
uniform vec3 uLightDirection[AURORA_MAX_LIGHTS];  // world space, normalized - meaningful for spot/directional
uniform vec3 uLightDiffuse[AURORA_MAX_LIGHTS];
uniform vec3 uLightSpecular[AURORA_MAX_LIGHTS];
uniform vec4 uLightAttenuation[AURORA_MAX_LIGHTS]; // range, constant, linear, quadratic
uniform float uLightType[AURORA_MAX_LIGHTS];
uniform vec2 uLightSpotCos[AURORA_MAX_LIGHTS];     // x=inner cos, y=outer cos
uniform int uLightCount;

// One light's contribution (diffuse+specular, Blinn-Phong - paritywith the
// existing shading model, PBR is a separate concern layered on top later).
// Shared between Aurora_EvaluateLights' loop (forward) and
// deferred_light.frag's single-light pass (indexed 0, one light per call).
vec3 Aurora_EvaluateSingleLight(int i, vec3 worldPos, vec3 normal, vec3 viewDir, vec3 albedo, float specStrength)
{
    float type = uLightType[i];
    vec3 toLight;
    float atten = 1.0;

    if (type == AURORA_LIGHT_DIRECTIONAL)
    {
        toLight = normalize(uLightPosition[i]); // already "direction toward the light" (-direction), see RenderSystem.cpp
    }
    else
    {
        vec3 delta = uLightPosition[i] - worldPos;
        float dist = length(delta);
        toLight = delta / max(dist, 0.0001);

        vec4 a = uLightAttenuation[i]; // range, constant, linear, quadratic
        atten = 1.0 / max(a.y + a.z * dist + a.w * dist * dist, 0.0001);
        if (a.x > 0.0) atten *= clamp(1.0 - (dist / a.x), 0.0, 1.0);

        if (type == AURORA_LIGHT_SPOT)
        {
            float cosAngle = dot(-toLight, normalize(uLightDirection[i]));
            vec2 spotCos = uLightSpotCos[i]; // x=inner, y=outer
            atten *= smoothstep(spotCos.y, spotCos.x, cosAngle);
        }
    }

    float ndotl = max(dot(normal, toLight), 0.0);
    vec3 diffuse = albedo * uLightDiffuse[i] * ndotl;

    vec3 halfVec = normalize(toLight + viewDir);
    float specAngle = max(dot(normal, halfVec), 0.0);
    vec3 specular = uLightSpecular[i] * pow(specAngle, 32.0) * step(0.0001, ndotl) * specStrength;

    return (diffuse + specular) * atten;
}

// Sums every light currently affecting this draw (uLightCount, already
// culled per-object on the CPU - see file header). Ambient/ shadow are the
// caller's own responsibility (see csm_scene.frag for how the two combine
// with Aurora_SampleCSM).
vec3 Aurora_EvaluateLights(vec3 worldPos, vec3 normal, vec3 viewDir, vec3 albedo, float specStrength)
{
    vec3 result = vec3(0.0);
    for (int i = 0; i < AURORA_MAX_LIGHTS; ++i)
    {
        if (i >= uLightCount) break;
        result += Aurora_EvaluateSingleLight(i, worldPos, normal, viewDir, albedo, specStrength);
    }
    return result;
}
