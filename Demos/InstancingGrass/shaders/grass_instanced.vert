layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 3) in vec2 aTexCoord;

// Per-instance world matrix, one vec4 per column - fed by a second vertex
// buffer with glVertexAttribDivisor(loc, 1) (see
// RenderSystem::renderSubMeshInstanced). Locations start right after every
// semantic VertexDeclaration::getAttribLocation() can produce.
layout(location = 11) in vec4 iModelCol0;
layout(location = 12) in vec4 iModelCol1;
layout(location = 13) in vec4 iModelCol2;
layout(location = 14) in vec4 iModelCol3;

uniform mat4 uProj;
uniform mat4 uView;
uniform float uTime;

out vec3 vNormal;
out vec2 vTexCoord;
out float vHeight;

void main()
{
    mat4 uModel = mat4(iModelCol0, iModelCol1, iModelCol2, iModelCol3);

    vec3 pos = aPos;

    // Same wind wave as the non-instanced Grass demo - per-vertex, so it
    // costs nothing extra to keep even though the transform is now per-instance.
    float factor = 1.0 - aTexCoord.y;
    pos.x += sin(uTime * 2.0 + pos.x * 0.1 + pos.z * 0.1) * factor * 2.0;
    pos.z += sin(uTime * 1.6 + pos.x * 0.13 - pos.z * 0.07) * factor * 2.0;

    gl_Position = uProj * uView * uModel * vec4(pos, 1.0);

    vNormal = mat3(transpose(inverse(uModel))) * aNormal;
    vTexCoord = aTexCoord;
    vHeight = 1.0 - aTexCoord.y;
}
