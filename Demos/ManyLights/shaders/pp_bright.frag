
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uInputTex;
uniform float uThreshold;

void main()
{
    vec3 c = texture(uInputTex, vUV).rgb;
    float brightness = max(c.r, max(c.g, c.b));
    float contrib = max(0.0, brightness - uThreshold) / max(brightness, 0.0001);
    FragColor = vec4(c * contrib, 1.0);
}
