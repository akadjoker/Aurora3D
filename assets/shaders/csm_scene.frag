#pragma include "shaders/shadow_csm.glsl"

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in float vViewDepth;

uniform vec3 uColor;
uniform sampler2D uColorTex;
uniform float uUseColorTex;    // >0.5: modulate uColor by uColorTex; 0.0: uColorTex not bound
uniform vec3 uLightDir;    // direction the light travels, normalized
uniform vec3 uLightColour;
uniform vec3 uAmbient;
// Second, non-shadow-casting fill light - matches the original Ogre
// ShadowsDemo's pair (Shadows.h: mSunLight = fixed/dim/shadowed,
// mLight = movable/reddish point light, not the shadow-casting one). Only
// the CSM-driven uLightDir/uLightColour light casts shadows here; this is
// a plain point-light diffuse term with no shadow lookup, same as Ogre's
// mLight when running in SHADOWTYPE_TEXTURE_MODULATIVE (Shadows.h line 424:
// "So turn off shadows on the direct light" is the inverse case, but the
// principle - one shadowed key light plus one unshadowed fill light - is
// the same).
uniform vec3 uFillLightPos;
uniform vec3 uFillLightColour;
uniform float uFillLightRange;
// Fase 6 debug overlay: >0.5 tints the lit result by which cascade this
// fragment sampled (red/green/blue/yellow, near to far - see
// Aurora_CascadeDebugColour), so cascade coverage/handoff can be judged
// visually instead of guessed at. Off (0.0) by default - toggled by demos
// that declare it (see CSShadowsDemo's F5 key).
uniform float uDebugShowCascades;

out vec4 FragColor;

void main()
{
    vec3 n = normalize(vNormal);
    vec3 l = normalize(uLightDir);

    vec3 baseColour = uColor;
    if (uUseColorTex > 0.5)
        baseColour *= texture(uColorTex, vUV).rgb;

    float ndotl = max(dot(n, -l), 0.0);
    float shadow = Aurora_SampleCSM(vWorldPos, n, l, vViewDepth);

    vec3 ambient = baseColour * uAmbient;
    vec3 diffuse = baseColour * uLightColour * ndotl * shadow;

    vec3 toFill = uFillLightPos - vWorldPos;
    float fillDist = length(toFill);
    vec3 fillDir = toFill / max(fillDist, 0.0001);
    float fillAtten = clamp(1.0 - fillDist / max(uFillLightRange, 1.0), 0.0, 1.0);
    float fillNdotl = max(dot(n, fillDir), 0.0);
    vec3 fillDiffuse = baseColour * uFillLightColour * fillNdotl * fillAtten * fillAtten;

    vec3 litColour = ambient + diffuse + fillDiffuse;

    if (uDebugShowCascades > 0.5)
    {
        int cascade = Aurora_SelectCascade(vViewDepth);
        vec3 tint = Aurora_CascadeDebugColour(cascade);
        litColour = mix(litColour, tint, 0.65);
    }

    FragColor = vec4(litColour, 1.0);
}
