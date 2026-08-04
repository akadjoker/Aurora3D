in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uEquirectangularMap;
uniform vec3 uFaceForward;
uniform vec3 uFaceRight;
uniform vec3 uFaceUp;

#pragma include "shaders/ibl_face_direction.glsl"

void main()
{
    vec3 d = Aurora_IBLFaceDirection(vUV, uFaceForward, uFaceRight, uFaceUp);
    vec2 uv = vec2(atan(d.z, d.x), asin(clamp(d.y, -1.0, 1.0)));
    uv *= vec2(0.15915494309, 0.31830988618);
    uv += 0.5;
    FragColor = vec4(texture(uEquirectangularMap, uv).rgb, 1.0);
}
