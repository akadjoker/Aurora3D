#define MAX_LIGHTS 8
#pragma include "shaders/pbr_brdf.glsl"
#pragma include "shaders/ibl_lighting.glsl"

in vec3 vWorldPos;
in vec3 vNormal;

uniform vec3 uAlbedo;
uniform int uLightCount;
uniform vec3 uLightPosition[MAX_LIGHTS];
uniform vec3 uLightDiffuse[MAX_LIGHTS];
uniform vec4 uLightAttenuation[MAX_LIGHTS]; // range, constant, linear, quadratic
uniform vec3 uCameraPosition;
uniform float uMetallic;
uniform float uRoughness;
uniform float uAO;
uniform vec3 uEmissive;

out vec4 FragColor;

void main()
{
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCameraPosition - vWorldPos);
    vec3 color = (uUseIBL > 0.5 ?
        Aurora_EvaluateIBL(uAlbedo, uMetallic, uRoughness, uAO, N, V) :
        uAlbedo * 0.04 * clamp(uAO, 0.0, 1.0)) + uEmissive;

    for (int i = 0; i < uLightCount; ++i)
    {
        vec3 toLight = uLightPosition[i] - vWorldPos;
        float dist = length(toLight);
        vec3 L = toLight / max(dist, 0.0001);

        vec4 att = uLightAttenuation[i];
        float atten = 1.0 / max(att.y + att.z * dist + att.w * dist * dist, 0.0001);

        color += Aurora_EvaluateDirectPBR(uAlbedo, uMetallic, uRoughness,
                                           N, V, L, uLightDiffuse[i] * atten);
    }

    FragColor = vec4(color, 1.0);
}
