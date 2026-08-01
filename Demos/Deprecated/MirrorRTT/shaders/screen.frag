in vec2 vTexCoord;

uniform sampler2D uScreenTex;

out vec4 FragColor;

void main()
{
    FragColor = texture(uScreenTex, vTexCoord);
}
