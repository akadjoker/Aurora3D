#version 330 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 3) in vec2 aTexCoord;

uniform mat4 uProj;
uniform mat4 uView;
uniform mat4 uModel;
uniform float uTime;

out vec3 vNormal;
out vec2 vTexCoord;
out float vHeight;

void main()
{
    vec3 pos = aPos;

    // Simple wind wave: sway the top of the grass more than the bottom
    float sway = sin(uTime * 2.0 + pos.x * 0.1 + pos.z * 0.1) * (aPos.y / 40.0) * 2.0;
   pos.x += sway;

    gl_Position = uProj * uView * uModel * vec4(pos, 1.0);

    vNormal = mat3(transpose(inverse(uModel))) * aNormal;
    vTexCoord = aTexCoord;
    vHeight = aPos.y / 40.0;
}
