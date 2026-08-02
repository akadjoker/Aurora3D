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
// PCF tap radius per cascade - kernel is (2r+1)x(2r+1). Unlike bias, this is
// safe to vary per cascade: each cascade only ever reads its own array
// layer, so there's no cross-cascade comparison for a mismatch to show up
// in. Defaults to 2 (5x5) on the near cascades and 1 (3x3) on the far ones
// (CascadedShadowMap's ctor) - far cascades already cover so much world
// space per texel that extra taps buy no visible softness, only cost.
uniform int uCsmPcfRadius[AURORA_MAX_CASCADES];
uniform int uCsmNumCascades;
// Selects which of Aurora_SampleCascadeLayer's PCF kernels to use - all
// three stay in the codebase side by side (nothing here gets deleted when a
// new one is added) so they can be A/B'd against each other on demand:
//   0 = dynamic per-cascade box, -uCsmPcfRadius[layer]..+uCsmPcfRadius[layer]
//       (the default - see CascadedShadowMap's ctor for the per-cascade
//       radius values). Uniform-driven bound, can't be compiler-unrolled.
//   1 = constant 5x5 box (-2..2), same tap COUNT as mode 0's near cascades
//       but with a real compile-time-constant loop bound - isolates the
//       "can the compiler unroll this" cost from the "how many taps" cost.
//   2 = Horde3D's 5-tap 30-degree-rotated disk (ported from
//       Horde3D/Binaries/Content/shaders/utilityLib/fragLighting.glsl's
//       PCF() - see git history/session notes for the exact source). 5
//       taps instead of 9-25, at the cost of a coarser/more dithered
//       falloff than a full box since there's no hardware bilinear PCF
//       fused into each tap here (Horde3D uses sampler2DShadow for that;
//       this engine deliberately doesn't - see the "sampler2DArrayShadow
//       was unreliable" note elsewhere in this file's history). Meant for
//       fill-rate-bound cases (camera close to dense geometry, most of the
//       screen shaded) where mode 0/1's tap count is the actual bottleneck.
// Float, not int: GpuProgramParameters::setNamedConstant only has float
// overloads (same reason uCsmDisableBlend/uDebugShowCascades are floats
// compared against 0.5 instead of real bools/ints) - compared with > 1.5 /
// > 0.5 below instead of ==.
uniform float uCsmPcfMode;
uniform float uCsmBlendBand;         // fraction of a cascade's own depth range used to cross-fade into the next
uniform float uCsmInvShadowMapSize;  // 1/resolution - cascades are always square
// Debug/comparison switch: >0.5 disables the cross-cascade lerp entirely
// (hard cut at the split instead), to A/B against Ogre-Next's own blended
// DoDirectionalShadowMaps technique when the blend itself looks worse than
// a clean cut (e.g. two differently-registered cascades ghosting together).
uniform float uCsmDisableBlend;

// One cascade's shadow factor: 0 = fully shadowed, 1 = fully lit. Manual 3x3
// PCF: fetch raw depth from a plain sampler2DArray and compare ourselves
// with step(), instead of trusting sampler2DArrayShadow's hardware compare
// path (GL_TEXTURE_COMPARE_MODE) - more predictable across GL3.3/GLES3.0/
// WebGL2 drivers, at the cost of one branch-free comparison per tap instead
// of getting it fused into the texture fetch.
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

    // See uCsmPcfMode's own comment above for what each mode trades off -
    // all three are kept, this just picks which one runs.
    float sum = 0.0;
    float count = 0.0;
    if (uCsmPcfMode > 1.5)
    {
        // Horde3D's 5-tap 30-degree-rotated disk (ported, not invented -
        // see uCsmPcfMode's comment for the exact source file/function).
        // sin(30)=0.5, cos(30)=0.866 - the four outer taps sit on a
        // hexagon around the centre tap instead of a box grid, giving a
        // less axis-aligned (less "boxy") falloff pattern for 5x fewer
        // fetches than the near-cascade default box kernel.
        vec2 o0 = vec2(-0.866, 0.5) * uCsmInvShadowMapSize;
        vec2 o1 = vec2(-0.866, -0.5) * uCsmInvShadowMapSize;
        vec2 o2 = vec2(0.866, -0.5) * uCsmInvShadowMapSize;
        vec2 o3 = vec2(0.866, 0.5) * uCsmInvShadowMapSize;
        sum += step(compareDepth, texture(uCsmShadowMap, vec3(uv.xy, float(layer))).r);
        sum += step(compareDepth, texture(uCsmShadowMap, vec3(uv.xy + o0, float(layer))).r);
        sum += step(compareDepth, texture(uCsmShadowMap, vec3(uv.xy + o1, float(layer))).r);
        sum += step(compareDepth, texture(uCsmShadowMap, vec3(uv.xy + o2, float(layer))).r);
        sum += step(compareDepth, texture(uCsmShadowMap, vec3(uv.xy + o3, float(layer))).r);
        count = 5.0;
    }
    else if (uCsmPcfMode > 0.5)
    {
        // Compile-time-constant 5x5 bound - a real unrollable loop, for A/B
        // comparison against mode 0's dynamic-radius one.
        for (int dy = -2; dy <= 2; ++dy)
        {
            for (int dx = -2; dx <= 2; ++dx)
            {
                vec2 offs = vec2(float(dx), float(dy)) * uCsmInvShadowMapSize;
                float storedDepth = texture(uCsmShadowMap, vec3(uv.xy + offs, float(layer))).r;
                sum += step(compareDepth, storedDepth);
                count += 1.0;
            }
        }
    }
    else
    {
        // Default: dynamic per-cascade box - the blocky/staircase
        // silhouette at shadow edges was every tap landing on a single
        // GL_NEAREST texel with no sub-texel blending at all; more taps
        // spread over a wider footprint gives a genuinely smoother
        // gradient, but that only matters on cascades fine enough for it
        // to be visible (see CascadedShadowMap's ctor for the radii).
        int r = uCsmPcfRadius[layer];
        for (int dy = -r; dy <= r; ++dy)
        {
            for (int dx = -r; dx <= r; ++dx)
            {
                vec2 offs = vec2(float(dx), float(dy)) * uCsmInvShadowMapSize;
                float storedDepth = texture(uCsmShadowMap, vec3(uv.xy + offs, float(layer))).r;
                // GL depth convention: 0=near, 1=far. compareDepth<=storedDepth
                // means nothing recorded is closer to the light than this
                // receiver point at that texel, i.e. lit.
                sum += step(compareDepth, storedDepth);
                count += 1.0;
            }
        }
    }
    return sum / count;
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
