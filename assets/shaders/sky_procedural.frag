// Procedural sky driven by the sun's elevation - i.e. by time of day, since
// the sun direction IS the scene's directional light. Ported from razor3d's
// kSkyFS (razor3d/scene/src/SceneShaders.hpp).
//
// One addition over that original: uAmbient (the scene's ambient colour)
// sets the night floor, so the sky agrees with how the scene is actually lit
// instead of fading to a hardcoded blue-black that may not match.
//
// Every colour constant here is deliberately a plain literal rather than a
// uniform - this is the shader you tune by editing and re-running, no
// recompile needed (see MaterialManager::registerProgramKind's file-based
// shaders).

in vec2 vUV;
out vec4 FragColor;

uniform mat4 uInvViewProj;
uniform vec3 uCameraPosition;
uniform vec3 uSunDir;   // direction TO the sun
uniform vec3 uAmbient;  // scene ambient - the night sky floor

void main()
{
    vec2 ndc = vUV * 2.0 - 1.0;
    vec4 farPt = uInvViewProj * vec4(ndc, 1.0, 1.0);
    vec3 dir = normalize(farPt.xyz / farPt.w - uCameraPosition);

    float sunH = uSunDir.y;                        // sun elevation
    float day = smoothstep(-0.08, 0.25, sunH);     // 0 night .. 1 day
    float dusk = 1.0 - smoothstep(0.08, 0.45, abs(sunH));

    vec3 nightZenith = uAmbient * 0.25;
    vec3 nightHorizon = uAmbient * 0.5;
    vec3 zenith = mix(nightZenith, vec3(0.22, 0.45, 0.85), day);
    vec3 horizon = mix(nightHorizon, vec3(0.72, 0.82, 0.92), day);

    // dusk tint hugs the horizon around the sun's azimuth
    vec3 flatDir = normalize(vec3(dir.x, 0.0, dir.z + 1e-4));
    vec3 flatSun = normalize(vec3(uSunDir.x, 0.0, uSunDir.z + 1e-4));
    float toSun = max(dot(flatDir, flatSun), 0.0);
    horizon = mix(horizon, vec3(0.98, 0.48, 0.20), dusk * pow(toSun, 3.0) * 0.85);

    float h = clamp(dir.y, 0.0, 1.0);
    vec3 col = mix(horizon, zenith, pow(h, 0.6));
    if (dir.y < 0.0) // haze below the horizon line
        col = mix(horizon, horizon * 0.55, clamp(-dir.y * 3.0, 0.0, 1.0));

    // sun disc + halo, fading out once it sets
    float sunVis = smoothstep(-0.12, -0.02, sunH);
    float d = dot(dir, uSunDir);
    float disc = smoothstep(0.9993, 0.9998, d);
    float halo = pow(max(d, 0.0), 400.0) * 0.5 + pow(max(d, 0.0), 32.0) * 0.12;
    vec3 sunColor = mix(vec3(1.0, 0.45, 0.15), vec3(1.0, 0.98, 0.92), smoothstep(0.0, 0.35, sunH));
    col += sunColor * (disc * 1.2 + halo) * sunVis;

    FragColor = vec4(col, 1.0);
}
