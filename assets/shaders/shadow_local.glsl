// Local (point/spot) light shadows - shared by BOTH lighting paths:
//   forward_lighting.glsl  -> inside its per-light loop
//   deferred_light.frag    -> for the single light that pass resolves
// Rendering the maps is pipeline-agnostic (SceneShadows does it once); only
// consumption differs, and keeping it here means the two paths can't drift.
//
// Slots, not one map per light: SceneShadows hands out 2 point + 2 spot slots
// per frame. A light with no slot passes -1 and every function below returns
// 1.0 (fully lit), so a scene with no shadow-casting local lights costs
// nothing and needs no separate shader.
//
// As with shadow_csm.glsl, all of these uniforms are engine-uploaded by fixed
// name; no material ever declares them.

uniform samplerCube uPointShadow0;
uniform samplerCube uPointShadow1;
uniform sampler2D uSpotShadow0;
uniform sampler2D uSpotShadow1;
uniform mat4 uSpotShadowMat[2];

// Distance stored in the cubes is normalised by the light's range, so the
// compare is range-independent.
uniform float uLocalShadowBias;

float Aurora_PointCubeSample(int slot, vec3 dir)
{
    if (slot == 0) return texture(uPointShadow0, dir).r;
    return texture(uPointShadow1, dir).r;
}

float Aurora_SpotMapSample(int slot, vec2 uv)
{
    if (slot == 0) return texture(uSpotShadow0, uv).r;
    return texture(uSpotShadow1, uv).r;
}

// fragToLight points FROM the fragment TO the light (world space, unnormalised).
float Aurora_PointShadow(int slot, vec3 fragToLight, float range)
{
    if (slot < 0 || range <= 0.0) return 1.0;

    float current = length(fragToLight) / range;
    if (current > 1.0) return 1.0; // past the light's reach - nothing to occlude

    // Sample along -fragToLight: the cube was rendered looking outward from
    // the light, so the lookup direction is light -> fragment.
    vec3 dir = -fragToLight;
    float closest = Aurora_PointCubeSample(slot, dir);
    return (current - uLocalShadowBias) > closest ? 0.0 : 1.0;
}

float Aurora_SpotShadow(int slot, vec3 worldPos)
{
    if (slot < 0) return 1.0;

    vec4 lp = uSpotShadowMat[slot] * vec4(worldPos, 1.0);
    if (lp.w <= 0.0) return 1.0; // behind the spot
    vec3 p = lp.xyz / lp.w;
    p = p * 0.5 + 0.5;
    // Outside the map (or past its far plane) means unshadowed, not black.
    if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0 || p.z > 1.0) return 1.0;

    float closest = Aurora_SpotMapSample(slot, p.xy);
    return (p.z - uLocalShadowBias) > closest ? 0.0 : 1.0;
}
