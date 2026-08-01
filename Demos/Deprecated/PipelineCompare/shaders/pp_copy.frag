
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uInputTex;

void main()
{
    FragColor = vec4(texture(uInputTex, vUV).rgb, 1.0);
}
