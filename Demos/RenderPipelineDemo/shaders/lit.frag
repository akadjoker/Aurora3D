#define MAX_LIGHTS 8

in vec3 vWorldPos;
in vec3 vNormal;

uniform vec3 uAlbedo;
uniform int uLightCount;
uniform vec3 uLightPosition[MAX_LIGHTS];
uniform vec3 uLightDiffuse[MAX_LIGHTS];
uniform vec4 uLightAttenuation[MAX_LIGHTS]; // range, constant, linear, quadratic

out vec4 FragColor;

void main()
{
    vec3 N = normalize(vNormal);
    vec3 color = uAlbedo * 0.04; // flat ambient floor so unlit faces aren't pure black

    for (int i = 0; i < uLightCount; ++i)
    {
        vec3 toLight = uLightPosition[i] - vWorldPos;
        float dist = length(toLight);
        vec3 L = toLight / max(dist, 0.0001);

        float diff = max(dot(N, L), 0.0);

        vec4 att = uLightAttenuation[i];
        float atten = 1.0 / max(att.y + att.z * dist + att.w * dist * dist, 0.0001);

        color += uAlbedo * uLightDiffuse[i] * diff * atten;
    }

    FragColor = vec4(color, 1.0);
}
