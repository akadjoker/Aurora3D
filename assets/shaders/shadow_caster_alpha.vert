// Alpha-tested variant of shadow_caster.vert - carries UVs through so the
// fragment stage can sample the material's colour texture and discard,
// matching the receiver's own alpha cutout (foliage, fences, ...).
layout(location = 0) in vec3 aPos;
layout(location = 3) in vec2 aUV;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;

out vec2 vUV;

void main()
{
    vUV = aUV;
    gl_Position = uProj * uView * uModel * vec4(aPos, 1.0);
}
