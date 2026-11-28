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
    // O motor carrega as imagens sem inverter, por isso a primeira linha do
    // ficheiro (o topo do panorama, o ceu) fica em t=0, que para o GL e o
    // fundo da textura. Sem este flip o cubemap saia de pernas para o ar.
    uv.y = 1.0 - uv.y;
    FragColor = vec4(texture(uEquirectangularMap, uv).rgb, 1.0);
}
