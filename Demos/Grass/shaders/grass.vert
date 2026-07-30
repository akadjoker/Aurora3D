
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

    // Wind wave: v==0 is the blade tip, v==1 is the root (see GrassApp),
    // so (1-v) sways the tip fully and pins the root - same trick as
    // Ogre's GrassVp.glsl "factor = 1 - uv0.y".
    float factor = 1.0 - aTexCoord.y;
    pos.x += sin(uTime * 2.0 + pos.x * 0.1 + pos.z * 0.1) * factor * 2.0;
    pos.z += sin(uTime * 1.6 + pos.x * 0.13 - pos.z * 0.07) * factor * 2.0;

    gl_Position = uProj * uView * uModel * vec4(pos, 1.0);

    vNormal = mat3(transpose(inverse(uModel))) * aNormal;
    vTexCoord = aTexCoord;
    vHeight = 1.0 - aTexCoord.y;
}
