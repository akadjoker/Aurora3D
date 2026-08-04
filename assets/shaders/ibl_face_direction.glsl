vec3 Aurora_IBLFaceDirection(vec2 uv, vec3 forward, vec3 right, vec3 up)
{
    vec2 p = uv * 2.0 - 1.0;
    return normalize(forward + p.x * right + p.y * up);
}
