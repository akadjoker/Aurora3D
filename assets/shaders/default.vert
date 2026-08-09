layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 3) in vec2 aTexCoord;
layout(location = 4) in vec2 aTexCoord2;

// Fixed engine contract - always these names, RenderSystem uploads them by
// name every draw, no material ever declares them.
uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;

// Texture manipulation - from the material's texture_unit "scale".
uniform vec2 uTexScale;

out vec2 vUV;
out vec2 vUV2;
out vec3 vNormal;
out vec3 vWorldPos;

void main()
{
    vUV = aTexCoord * uTexScale;
    vUV2 = aTexCoord2; // never scaled - a lightmap unwrap is 1:1 by definition
    vNormal = mat3(transpose(inverse(uModel))) * aNormal;
    vec4 worldPos = uModel * vec4(aPos, 1.0);
    vWorldPos = worldPos.xyz;
    gl_Position = uProj * uView * worldPos;
}
