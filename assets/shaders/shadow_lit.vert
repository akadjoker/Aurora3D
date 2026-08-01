layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 3) in vec2 aTexCoord;
uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;

// See shadow_ambient.vert: gl_Position must be computed by the exact same
// expression in both, or this pass's LEQUAL depth test against the ambient
// pass fails in bands.
invariant gl_Position;

void main()
{
    vec4 worldPos = uModel * vec4(aPos, 1.0);
    vWorldPos = worldPos.xyz;
    vNormal = mat3(transpose(inverse(uModel))) * aNormal;
    vUV = aTexCoord;
    gl_Position = uProj * uView * worldPos;
}
