// Shared CSM receiver chunk, pulled in via:
//   #pragma include "shaders/shadow_csm.glsl"
// Uniforms are uploaded automatically by RenderSystem::uploadCameraUniforms()
// whenever a shader declares them and RenderSystem::setShadowMap() is set -
// see that function for the exact upload cadence. If no CascadedShadowMap is
// bound, uCsmNumCascades stays 0 and Aurora_SampleCSM() returns "fully lit"
// (1.0) for every pixel, so including this chunk is always safe even when a
// material is used without shadows.
//
// Contract: the caller must supply 'viewDepth', the fragment's distance
// along the MAIN CAMERA's forward axis (i.e. -(uView * vec4(worldPos,1)).z,
// computed once per vertex and interpolated - see csm_scene.vert for the
// reference pattern) - this is what's compared against uCsmSplitDepths to
// pick a cascade, matching PSSMSplitCalculator's own units.

#define AURORA_MAX_CASCADES 4

uniform sampler2DArray uCsmShadowMap;
uniform mat4 uCsmViewProj[AURORA_MAX_CASCADES];
uniform float uCsmSplitDepths[AURORA_MAX_CASCADES + 1];
uniform float uCsmConstantBias[AURORA_MAX_CASCADES];
uniform float uCsmNormalOffsetBias[AURORA_MAX_CASCADES];
uniform int uCsmNumCascades;
uniform float uCsmBlendBand;         // fraction of a cascade's own depth range used to cross-fade into the next
uniform float uCsmInvShadowMapSize;  // 1/resolution - cascades are always square
// Debug/comparison switch: >0.5 disables the cross-cascade lerp entirely
// (hard cut at the split instead), to A/B against Ogre-Next's own blended
// DoDirectionalShadowMaps technique when the blend itself looks worse than
// a clean cut (e.g. two differently-registered cascades ghosting together).
uniform float uCsmDisableBlend;

// One cascade's shadow factor: 0 = fully shadowed, 1 = fully lit.
//
// PCF: Horde3D's 5-tap 30-degree-rotated disk, ported from
// Horde3D/Binaries/Content/shaders/utilityLib/fragLighting.glsl's PCF()
// (see that engine's egLight.cpp/egRenderer.cpp for the surrounding light/
// shadow model this was pulled from). This branch's earlier version also
// carried two other kernels (a per-cascade dynamic-radius box and a
// constant-bound 5x5 box) purely to A/B fetch-count and loop-unrolling
// cost against this one - that comparison is done (Horde3D's kernel won on
// the fill-rate-bound scenes that mattered, Sponza/Powerplant viewed from
// inside dense geometry) and its history lives on the shadows branch;
// carrying three interchangeable kernels forward here would just be dead
// weight now that the question's answered.
//
// Manual compare (plain sampler2DArray + step()), not sampler2DArrayShadow's
// hardware compare path (GL_TEXTURE_COMPARE_MODE) - that was tried earlier
// this project and proved unreliable across this engine's GL3.3/GLES3.0/
// WebGL2 targets, so unlike Horde3D (which leans on sampler2DShadow's free
// per-tap bilinear PCF) every tap here is a plain fetch + explicit compare.
float Aurora_SampleCascadeLayer(int layer, vec3 worldPos, vec3 normal, vec3 lightDir)
{
    float ndotl = clamp(dot(normal, -lightDir), 0.0, 1.0);
    vec3 offsetPos = worldPos + normal * (uCsmNormalOffsetBias[layer] * (1.0 - ndotl));

    vec4 lightClip = uCsmViewProj[layer] * vec4(offsetPos, 1.0);
    vec3 ndc = lightClip.xyz / lightClip.w;
    vec3 uv = ndc * 0.5 + 0.5;

    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0 || uv.z < 0.0 || uv.z > 1.0)
        return 1.0;

    // Classic Ogre's SGX_ShadowPCF4 clamps depth to [0,1] before comparing
    // ("depth must be clamped to support floating-point depth formats...").
    // uv.z is already known in-range from the bounds check above, but
    // subtracting the bias can push it slightly negative right at a
    // cascade's own near plane - clamp so that never reads as "always lit".
    float compareDepth = clamp(uv.z - uCsmConstantBias[layer], 0.0, 1.0);

    // sin(30)=0.5, cos(30)=0.866 - the four outer taps sit on a hexagon
    // around the centre tap instead of a box grid, giving a less
    // axis-aligned falloff pattern for 5 fetches total.
    vec2 o0 = vec2(-0.866, 0.5) * uCsmInvShadowMapSize;
    vec2 o1 = vec2(-0.866, -0.5) * uCsmInvShadowMapSize;
    vec2 o2 = vec2(0.866, -0.5) * uCsmInvShadowMapSize;
    vec2 o3 = vec2(0.866, 0.5) * uCsmInvShadowMapSize;
    float sum = 0.0;
    sum += step(compareDepth, texture(uCsmShadowMap, vec3(uv.xy, float(layer))).r);
    sum += step(compareDepth, texture(uCsmShadowMap, vec3(uv.xy + o0, float(layer))).r);
    sum += step(compareDepth, texture(uCsmShadowMap, vec3(uv.xy + o1, float(layer))).r);
    sum += step(compareDepth, texture(uCsmShadowMap, vec3(uv.xy + o2, float(layer))).r);
    sum += step(compareDepth, texture(uCsmShadowMap, vec3(uv.xy + o3, float(layer))).r);
    return sum / 5.0;
}

// Which cascade viewDepth falls into (-1 if no shadow map is bound). Exposed
// separately from Aurora_SampleCSM so debug overlays (Fase 6 - cascade tint)
// can show the selection without duplicating the split-search loop.
int Aurora_SelectCascade(float viewDepth)
{
    if (uCsmNumCascades <= 0)
        return -1;

    int cascade = uCsmNumCascades - 1;
    for (int i = 0; i < AURORA_MAX_CASCADES; ++i)
    {
        if (i >= uCsmNumCascades) break;
        if (viewDepth <= uCsmSplitDepths[i + 1]) { cascade = i; break; }
    }
    return cascade;
}

// Red/green/blue/yellow, near to far - matches CSMFitDebug's wireframe
// colours so the two debug views read consistently.
vec3 Aurora_CascadeDebugColour(int cascade)
{
    if (cascade == 0) return vec3(0.9, 0.27, 0.27);
    if (cascade == 1) return vec3(0.35, 0.86, 0.35);
    if (cascade == 2) return vec3(0.35, 0.59, 0.9);
    if (cascade == 3) return vec3(0.9, 0.82, 0.27);
    return vec3(0.5); // no shadow map bound / out of range
}

// Picks the cascade viewDepth falls into, samples it, and cross-fades into
// the next cascade near the split boundary (Ogre-Next's DoDirectionalShadowMaps
// technique - each cascade computes its own light-space position rather than
// reprojecting, so the blend is a plain lerp between two real samples).
float Aurora_SampleCSM(vec3 worldPos, vec3 normal, vec3 lightDir, float viewDepth)
{
    int cascade = Aurora_SelectCascade(viewDepth);
    if (cascade < 0)
        return 1.0;

    float shadow = Aurora_SampleCascadeLayer(cascade, worldPos, normal, lightDir);

    float splitNear = uCsmSplitDepths[cascade];
    float splitFar = uCsmSplitDepths[cascade + 1];
    float blendDist = (splitFar - splitNear) * uCsmBlendBand;

    if (uCsmDisableBlend <= 0.5 && cascade < uCsmNumCascades - 1 && blendDist > 0.0001 && viewDepth > splitFar - blendDist)
    {
        float nextShadow = Aurora_SampleCascadeLayer(cascade + 1, worldPos, normal, lightDir);
        float t = clamp((viewDepth - (splitFar - blendDist)) / blendDist, 0.0, 1.0);
        shadow = mix(shadow, nextShadow, t);
    }

    return shadow;
}
