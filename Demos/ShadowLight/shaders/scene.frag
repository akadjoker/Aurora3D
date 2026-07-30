
in vec3 vNormal;
in vec3 vWorldPos;
in vec4 vLightSpacePos;

uniform sampler2D uShadowMap;
uniform vec3 uLightDir;
uniform vec3 uLightColor;
uniform vec3 uCameraPos;

out vec4 FragColor;

float shadowFactor(vec4 lightSpacePos)
{
    vec3 proj = lightSpacePos.xyz / lightSpacePos.w;
    proj = proj * 0.5 + 0.5;
    if (proj.z > 1.0 || proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0)
        return 0.0;

    float closest = texture(uShadowMap, proj.xy).r;
    float current = proj.z;
    float bias = 0.005;
    return (current - bias > closest) ? 0.35 : 1.0;
}

void main()
{
    vec3 N = normalize(vNormal);
    vec3 L = normalize(-uLightDir);
    float diff = max(dot(N, L), 0.0);

    vec3 V = normalize(uCameraPos - vWorldPos);
    vec3 H = normalize(L + V);
    float spec = pow(max(dot(N, H), 0.0), 32.0);

    float shad = shadowFactor(vLightSpacePos);
    vec3 ambient = vec3(0.08, 0.08, 0.12);
    vec3 color = ambient + uLightColor * (diff * shad + 0.15) + vec3(1.0) * spec * shad;
    FragColor = vec4(color, 1.0);
}
