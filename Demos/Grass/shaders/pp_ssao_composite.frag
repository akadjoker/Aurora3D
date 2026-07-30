
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uSceneTex;
uniform sampler2D uAOTex;
uniform float uIntensity;

void main()
{
    vec3 scene = texture(uSceneTex, vUV).rgb;
    float ao = texture(uAOTex, vUV).r;
    ao = mix(1.0, ao, uIntensity);
    FragColor = vec4(scene * ao, 1.0);
}
