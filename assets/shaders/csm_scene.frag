#pragma include "shaders/shadow_csm.glsl"
#pragma include "shaders/forward_lighting.glsl"

in vec3 vWorldPos;
in vec3 vNormal;
in vec4 vTangent;
in vec2 vUV;
in float vViewDepth;

uniform vec3 uColor;
uniform sampler2D uColorTex;
uniform float uUseColorTex;    // >0.5: modulate uColor by uColorTex; 0.0: uColorTex not bound
// uUseNormalTex/uUseSpecularTex are set automatically by RenderSystem::applyPass()
// from whether this Pass declared a "uNormalTex"/"uSpecularTex" texture unit -
// see its own comment, no per-material/per-frame uniform bookkeeping needed here.
uniform sampler2D uNormalTex;
uniform float uUseNormalTex;
uniform sampler2D uSpecularTex;
uniform float uUseSpecularTex;
uniform vec3 uLightDir;    // sun direction the light travels, normalized - shadowed via Aurora_SampleCSM
uniform vec3 uLightColour;
uniform vec3 uAmbient;
uniform vec3 uCameraPosition;

uniform float uDebugShowCascades;
// Live bump-mapping debug: outputs the actual computed per-pixel normal as
// a colour (n*0.5+0.5, standard normal-visualization remap) instead of
// lighting it - bypasses everything else so you're looking at exactly what
// the TBN/normal-map math produced. A flat, unbumped surface facing +Z reads
// as a near-uniform pale blue (0.5,0.5,1.0); patchy/streaky colour variation
// on a surface that should look flat means the tangent basis is broken, not
// "the bump is just subtle." 1.0 = world-space normal, 2.0 = tangent-space
// normal (pre-TBN, straight off the texture) - lets you tell whether a bad
// result comes from the texture/tangent data itself or the TBN transform.
uniform float uDebugShowNormals;

out vec4 FragColor;

void main()
{
    vec3 geomNormal = normalize(vNormal);
    vec3 n = geomNormal;
    vec3 rawTangent = vTangent.xyz - geomNormal * dot(geomNormal, vTangent.xyz);
    vec3 debugTsNormal = vec3(0.0, 0.0, 1.0);
    if (uUseNormalTex > 0.5 && dot(rawTangent, rawTangent) > 1e-8)
    {
        // Tangent-space normal map -> world space via the interpolated TBN
        // (tangent/bitangent re-orthogonalized per-pixel against the
        // geometric normal - cheap and avoids re-normalizing in the vertex
        // stage every frame for skinned meshes).
        vec3 t = normalize(rawTangent);
        vec3 b = cross(geomNormal, t) * vTangent.w;
        mat3 tbn = mat3(t, b, geomNormal);
        vec3 tsNormal = texture(uNormalTex, vUV).rgb * 2.0 - 1.0;
        debugTsNormal = tsNormal;
        n = normalize(tbn * tsNormal);
    }

    if (uDebugShowNormals > 1.5)
    {
        FragColor = vec4(debugTsNormal * 0.5 + 0.5, 1.0);
        return;
    }
    else if (uDebugShowNormals > 0.5)
    {
        FragColor = vec4(n * 0.5 + 0.5, 1.0);
        return;
    }

    vec3 l = normalize(uLightDir);

    vec3 baseColour = uColor;
    if (uUseColorTex > 0.5)
        baseColour *= texture(uColorTex, vUV).rgb;

    float specStrength = uUseSpecularTex > 0.5 ? texture(uSpecularTex, vUV).r : 1.0;

    float ndotl = max(dot(n, -l), 0.0);
    float shadow = Aurora_SampleCSM(vWorldPos, n, l, vViewDepth);

    vec3 ambient = baseColour * uAmbient;
    vec3 diffuse = baseColour * uLightColour * ndotl * shadow;

    // Every other light in the scene (point/spot LightComponents), already
    // culled to the ones that actually matter to this object on the CPU
    // (Scene::queueEntry -> LightCuller.h) - unshadowed, same as the old
    // hand-rolled "fill light" this replaces, but now a real Light instead
    // of one hardcoded uniform per demo.
    vec3 viewDir = normalize(uCameraPosition - vWorldPos);
    vec3 dynamicLights = Aurora_EvaluateLights(vWorldPos, n, viewDir, baseColour, specStrength);

    vec3 litColour = ambient + diffuse + dynamicLights;

    if (uDebugShowCascades > 0.5)
    {
        int cascade = Aurora_SelectCascade(vViewDepth);
        vec3 tint = Aurora_CascadeDebugColour(cascade);
        litColour = mix(litColour, tint, 0.65);
    }

    FragColor = vec4(litColour, 1.0);
}
