in vec2 vUV;
uniform sampler2D uColorTex;
out vec4 FragColor;
void main()
{
    vec3 albedo = texture(uColorTex, vUV).rgb;
    FragColor = vec4(albedo * 0.12, 1.0);
}
