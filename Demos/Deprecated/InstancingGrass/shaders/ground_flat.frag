in vec3 vNormal;

uniform vec3 uColour;
uniform vec3 uLightDir;
uniform vec3 uLightColour;

out vec4 FragColor;

void main()
{
    vec3 N = normalize(vNormal);
    vec3 L = normalize(-uLightDir);
    float diff = max(dot(N, L), 0.0);

    vec3 ambient = vec3(0.08, 0.09, 0.07);
    FragColor = vec4(uColour * (ambient + uLightColour * (diff + 0.15)), 1.0);
}
