// Shared by every sky mode. No geometry and no vertex buffer: one triangle
// synthesised from gl_VertexID, pinned to the far plane, exactly what
// RenderSystem::renderFullscreenPass() expects (it binds a VAO and issues a
// 3-vertex glDrawArrays with depth test/write and culling already off).

out vec2 vUV;

void main()
{
    vec2 corner = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    vUV = corner;
    gl_Position = vec4(corner * 2.0 - 1.0, 1.0, 1.0);
}
