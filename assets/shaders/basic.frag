in vec3 vWorldPos;
in vec3 vNormal;
uniform vec3 uColor;
uniform int uLightCount;
uniform vec3 uLightPos;
uniform vec3 uLightColor;
out vec4 FragColor;
void main()
{
    vec3 n = normalize(vNormal);
    vec3 ambient = uColor * 0.15;
    vec3 diffuse = vec3(0.0);
    if (uLightCount > 0)
    {
        vec3 l = normalize(uLightPos - vWorldPos);
        float ndl = max(dot(n, l), 0.0);
        diffuse = uColor * uLightColor * ndl;
    }
    FragColor = vec4(ambient + diffuse, 1.0);
}
