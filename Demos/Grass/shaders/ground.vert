layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 3) in vec2 aTexCoord;

uniform mat4 uProj;
uniform mat4 uView;
uniform mat4 uModel;

out vec3 vNormal;
out vec2 vTexCoord;
out float vHeight;

void main()
{
    gl_Position = uProj * uView * uModel * vec4(aPos, 1.0);

    vNormal = mat3(transpose(inverse(uModel))) * aNormal;
    vTexCoord = aTexCoord;
    vHeight = 0.0;
}
