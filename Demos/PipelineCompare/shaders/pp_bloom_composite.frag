
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uSceneTex;
uniform sampler2D uBloomTex;
uniform float uBloomIntensity;

void main()
{
    vec3 scene = texture(uSceneTex, vUV).rgb;
    vec3 bloom = texture(uBloomTex, vUV).rgb;
    FragColor = vec4(scene + bloom * uBloomIntensity, 1.0);
}
