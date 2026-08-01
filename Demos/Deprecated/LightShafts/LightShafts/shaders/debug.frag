#version 330 core

in vec2 vTexCoord;

uniform sampler2D uShadowMap;

out vec4 FragColor;

void main()
{
    float d = texture(uShadowMap, vTexCoord).r;
    FragColor = vec4(d, d, d, 1.0);
}
