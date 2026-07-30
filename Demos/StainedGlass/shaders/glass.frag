
in vec3 vNormal;
in vec4 vColor;

uniform vec3 uLightDir;

out vec4 FragColor;

void main()
{
    vec3 N = normalize(vNormal);
    vec3 L = normalize(-uLightDir);
    float diff = max(dot(N, L), 0.0);
    vec3 ambient = vec3(0.05, 0.05, 0.08);
    vec3 lit = ambient + vColor.rgb * (diff + 0.25);
    FragColor = vec4(lit, vColor.a);
}
