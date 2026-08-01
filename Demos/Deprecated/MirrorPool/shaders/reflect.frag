
in vec3 vNormal;

uniform vec3 uColor;
uniform vec3 uLightDir;

out vec4 FragColor;

void main()
{
    vec3 N = normalize(vNormal);
    vec3 L = normalize(-uLightDir);
    float diff = max(dot(N, L), 0.0);
    vec3 ambient = vec3(0.04, 0.04, 0.06);
    FragColor = vec4(ambient + uColor * (diff + 0.25), 1.0);
}
