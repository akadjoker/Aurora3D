#pragma include "shaders/shadow_csm.glsl"
#pragma include "shaders/forward_lighting.glsl"

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in float vViewDepth;

uniform vec3 uColor;
uniform sampler2D uColorTex;
uniform float uUseColorTex;    // >0.5: modulate uColor by uColorTex; 0.0: uColorTex not bound
uniform vec3 uLightDir;    // sun direction the light travels, normalized - shadowed via Aurora_SampleCSM
uniform vec3 uLightColour;
uniform vec3 uAmbient;
uniform vec3 uCameraPosition;
 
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

    // Every other light in the scene (point/spot LightComponents), already
    // culled to the ones that actually matter to this object on the CPU
    // (Scene::queueEntry -> LightCuller.h) - unshadowed, same as the old
    // hand-rolled "fill light" this replaces, but now a real Light instead
    // of one hardcoded uniform per demo.
    vec3 viewDir = normalize(uCameraPosition - vWorldPos);
    vec3 dynamicLights = Aurora_EvaluateLights(vWorldPos, n, viewDir, baseColour);

    vec3 litColour = ambient + diffuse + dynamicLights;

    if (uDebugShowCascades > 0.5)
    {
        int cascade = Aurora_SelectCascade(vViewDepth);
        vec3 tint = Aurora_CascadeDebugColour(cascade);
        litColour = mix(litColour, tint, 0.65);
    }

    FragColor = vec4(litColour, 1.0);
}
