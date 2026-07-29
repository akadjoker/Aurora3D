#version 330 core

in vec3 vNormal;
in vec2 vTexCoord;
in float vHeight;

uniform vec3 uLightDir;
uniform vec3 uLightColour;

out vec4 FragColor;

void main()
{
    // Simple grass gradient: dark green at bottom, lighter at top
    vec3 baseGreen = vec3(0.05, 0.25, 0.05);
    vec3 topGreen  = vec3(0.35, 0.65, 0.15);
    vec3 albedo = mix(baseGreen, topGreen, vHeight);

    // Directional lighting
    vec3 N = normalize(vNormal);
    vec3 L = normalize(-uLightDir);
    float diff = max(dot(N, L), 0.0);

    vec3 ambient = vec3(0.03, 0.05, 0.03);
    vec3 color = ambient + albedo * uLightColour * (diff + 0.2);

    FragColor = vec4(color, 1.0);
}
