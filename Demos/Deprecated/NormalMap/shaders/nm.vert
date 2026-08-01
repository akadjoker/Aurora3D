
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 3) in vec2 aTexCoord; // VES_TEXTURE_COORDINATES(0)
layout(location = 8) in vec3 aTangent;  // VES_TANGENT

uniform mat4 uProj;
uniform mat4 uView;
uniform mat4 uModel;

out vec3 vWorldPos;
out vec2 vUV;
out mat3 vTBN; // tangent-to-world matrix

void main()
{
    mat3 nm = mat3(transpose(inverse(uModel)));
    vec3 T  = normalize(nm * aTangent);
    vec3 N  = normalize(nm * aNormal);
    T = normalize(T - dot(T, N) * N); // re-orthogonalise
    vec3 B  = cross(N, T);
    vTBN    = mat3(T, B, N);

    vec4 worldPos = uModel * vec4(aPos, 1.0);
    vWorldPos     = worldPos.xyz;
    vUV           = aTexCoord;
    gl_Position   = uProj * uView * worldPos;
}
