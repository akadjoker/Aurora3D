
// Fullscreen-triangle trick: 3 vertices, no vertex buffer, positions
// generated straight from gl_VertexID. Covers the whole viewport exactly
// once (the extra area past the screen edge is clipped away).
out vec2 vUV;

void main()
{
    vec2 pos = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    vUV = pos;
    gl_Position = vec4(pos * 2.0 - 1.0, 0.0, 1.0);
}
