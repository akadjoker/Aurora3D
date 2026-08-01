in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
uniform sampler2D uColorTex;
uniform int uLightCount;
uniform vec3 uLightPos;
uniform vec3 uLightColor;
out vec4 FragColor;
void main()
{
    vec3 texColor = texture(uColorTex, vUV).rgb;
    vec3 n = normalize(vNormal);
    vec3 ambient = texColor * 0.15;
    vec3 diffuse = vec3(0.0);
    if (uLightCount > 0)
    {
        vec3 l = normalize(uLightPos - vWorldPos);
        float ndl = max(dot(n, l), 0.0);
        diffuse = texColor * uLightColor * ndl;
    }
    FragColor = vec4(ambient + diffuse, 1.0);
}
