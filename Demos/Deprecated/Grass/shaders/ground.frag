
in vec3 vNormal;
in vec2 vTexCoord;
in float vHeight;

uniform sampler2D uDiffuseMap;
uniform vec3 uLightDir;
uniform vec3 uLightColour;

out vec4 FragColor;

void main()
{
    vec3 texColor = texture(uDiffuseMap, vTexCoord).rgb;

    vec3 N = normalize(vNormal);
    vec3 L = normalize(-uLightDir);
    float diff = max(dot(N, L), 0.0);

    vec3 ambient = vec3(0.08, 0.09, 0.07);
    vec3 color = texColor * (ambient + uLightColour * (diff + 0.15));

    FragColor = vec4(color, 1.0);
}
