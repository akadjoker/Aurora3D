 

uniform vec3 uTintColour;
uniform float uNoiseScale;
uniform float uFresnelBias;
uniform float uFresnelScale;
uniform float uFresnelPower;

uniform sampler2D uNoiseMap;
uniform sampler2D uReflectionTex;
uniform sampler2D uRefractionTex;
 
uniform sampler2D uRefractionDepth;
// Sun, from the engine's fixed contract (RenderSystem uploads these from the
// Scene's sun light). uLightDir points the way the light travels.
uniform vec3 uLightDir;
uniform vec3 uSunColour;

uniform float uCamNear;   // to linearize the depth sample
uniform float uCamFar;
uniform float uShoreFade; // world units over which the edge fades out

in vec3 vNoiseCoord;
in vec4 vClipPos;
in vec3 vEyeDir;
in vec3 vNormal;

out vec4 FragColor;

float linearDepth(float d)
{
    float z = d * 2.0 - 1.0;
    return 2.0 * uCamNear * uCamFar /
           (uCamFar + uCamNear - z * (uCamFar - uCamNear));
}

void main()
{
    // Do the tex projection manually so we can distort _after_
    vec2 ndc = (vClipPos.xy / vClipPos.w) * 0.5 + 0.5;

    // Per-pixel water depth: from the surface down to whatever the
    // refraction view saw here. Sampled at the UNdistorted UV so the depth
    // read stays stable even where the distortion is large.
    float floorDist = linearDepth(texture(uRefractionDepth, ndc).r);
    float waterDist = linearDepth(gl_FragCoord.z);
    // abs(): seen from underneath, the refraction view is the world ABOVE
    // the surface, so this difference comes out negative - the shoreline
    // fade only cares how far the surface is from what's behind it.
    float waterDepth = abs(floorDist - waterDist);
    // 0 right at the shore, 1 in open water
    float soft = clamp(waterDepth / uShoreFade, 0.0, 1.0);

    // Noise, calmed as the water gets shallow so the distorted lookup can't
    // drag submerged pixels up over the dry geometry at the edge.
    vec3 noiseNormal = (texture(uNoiseMap, (vNoiseCoord.xy / 5.0)).rgb - 0.5).rbg * uNoiseScale;
    vec2 distortion = noiseNormal.xz * soft;

    vec2 reflUV = clamp(vec2(ndc.x, 1.0 - ndc.y) + distortion, 0.001, 0.999);
    vec2 refrUV = clamp(ndc + distortion, 0.001, 0.999);

    // Re-orient the normal toward the viewer so the term stays correct from
    // underneath, where the geometric normal points away from the camera.
    vec3 N = normalize(vNormal);
    if (dot(vEyeDir, N) > 0.0) N = -N;

    // Fresnel. vEyeDir points eye -> surface, so dot() is negative on a
    // surface facing the camera: 1.0 + dot is near zero looking straight
    // down (refraction wins) and near one at grazing angles (reflection wins).
    float fresnel = uFresnelBias + uFresnelScale * pow(1.0 + dot(vEyeDir, N), uFresnelPower);
    fresnel = clamp(fresnel, 0.0, 1.0);

    // Reflection / refraction
    vec4 reflectionColour = texture(uReflectionTex, reflUV);
    vec4 refractionColour = texture(uRefractionTex, refrUV) + vec4(uTintColour, 1.0);

    // Specular sun glint (razor3d's kWaterFS). This is what actually puts the
    // sun ON the water: the mirrored reflection can only show the sun when it
    // sits low enough for the Fresnel term to favour reflection, and in an
    // enclosed courtyard that near-horizontal reflected ray hits a wall
    // instead of the sky. A direct specular term doesn't care about either -
    // it lights up whenever the surface normal bisects eye and sun.
    vec3 glintNormal = normalize(vec3(distortion.x * 8.0, 1.0, distortion.y * 8.0));
    vec3 viewDir = -vEyeDir; // vEyeDir points eye -> surface
    vec3 halfVec = normalize(viewDir - uLightDir);
    float glint = pow(max(dot(glintNormal, halfVec), 0.0), 120.0) * soft;
    vec4 lit = vec4(mix(refractionColour, reflectionColour, fresnel).rgb + uSunColour * glint, 1.0);

    // Alpha fades to nothing at the waterline, so the surface meets the pool
    // sides in a soft edge instead of a hard cut.
    float edge = clamp(waterDepth / (uShoreFade * 0.6), 0.0, 1.0);
    FragColor = vec4(lit.rgb, edge);
}
