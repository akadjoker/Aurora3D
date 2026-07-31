
#define MAX_LIGHTS 8

in vec3 vWorldPos;
in vec2 vUV;
in mat3 vTBN;

uniform sampler2D uNormalMap;
uniform vec3 uAlbedo;
uniform int  uLightCount;
uniform vec3 uLightPosition[MAX_LIGHTS];
uniform vec3 uLightDiffuse[MAX_LIGHTS];
uniform vec4 uLightAttenuation[MAX_LIGHTS];

out vec4 FragColor;

void main()
{
    // Decode tangent-space normal from map and transform to world space
    vec3 tsN = texture(uNormalMap, vUV).rgb * 2.0 - 1.0;
    vec3 N   = normalize(vTBN * tsN);

    vec3 color = uAlbedo * 0.06; // ambient floor

    for (int i = 0; i < uLightCount; ++i)
    {
        vec3 toLight = uLightPosition[i] - vWorldPos;
        float dist   = length(toLight);
        vec3  L      = toLight / max(dist, 0.0001);
        float diff   = max(dot(N, L), 0.0);
        vec4  att    = uLightAttenuation[i];
        float atten  = 1.0 / max(att.y + att.z * dist + att.w * dist * dist, 0.0001);
        color += uAlbedo * uLightDiffuse[i] * diff * atten;
    }

    // ACES + gamma inline
    const float a=2.51, b=0.03, c=2.43, d=0.59, e=0.14;
    color = clamp((color*(a*color+b))/(color*(c*color+d)+e), 0.0, 1.0);
    color = pow(color, vec3(1.0/2.2));

    FragColor = vec4(color, 1.0);
}
