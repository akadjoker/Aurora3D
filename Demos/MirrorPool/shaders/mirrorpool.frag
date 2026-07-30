
in vec3 vNormal;
in vec4 vProjCoord;

uniform sampler2D uReflectionTex;
uniform vec3 uLightDir;
uniform float uTime;

out vec4 FragColor;

void main()
{
    vec3 N = normalize(vNormal);
    vec3 L = normalize(-uLightDir);
    float diff = max(dot(N, L), 0.0);

    vec3 proj = vProjCoord.xyz / vProjCoord.w;
    proj = proj * 0.5 + 0.5;
    // subtle distortion moving with the waves
    proj.x += sin(vProjCoord.y * 8.0 + uTime * 2.0) * 0.008;
    proj.y += cos(vProjCoord.x * 6.0 + uTime * 1.5) * 0.008;
    vec3 reflection = texture(uReflectionTex, proj.xy).rgb;

    vec3 waterColor = vec3(0.05, 0.15, 0.25);
    vec3 color = mix(waterColor, reflection, 0.75) * (diff + 0.4);
    FragColor = vec4(color, 0.92);
}
