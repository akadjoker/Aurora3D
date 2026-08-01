
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 3) in vec2 aTexCoord;

uniform mat4 uProj;
uniform mat4 uView;
uniform mat4 uModel;
uniform mat4 uTextureViewProj;
uniform float uTime;

out vec3 vNormal;
out vec4 vProjCoord;

void main()
{
    vec3 pos = aPos;
    // gentle rolling waves
    pos.y += sin(aPos.x * 1.2 + uTime * 1.5) * 0.08
           + cos(aPos.z * 0.9 + uTime * 1.2) * 0.06;

    vec4 worldPos = uModel * vec4(pos, 1.0);
    gl_Position = uProj * uView * worldPos;

    vNormal = mat3(transpose(inverse(uModel))) * aNormal;
    vProjCoord = uTextureViewProj * worldPos;
}
