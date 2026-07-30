layout(location = 0) in vec3 aPos;
layout(location = 3) in vec2 aTexCoord;

uniform mat4 uProj;
uniform mat4 uView;
uniform mat4 uModel;

out vec2 vTexCoord;

void main()
{
    gl_Position = uProj * uView * uModel * vec4(aPos, 1.0);
    vTexCoord = aTexCoord;
}
