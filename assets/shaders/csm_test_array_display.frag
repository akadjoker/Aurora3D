// Fase 1 smoke test: samples one layer of a GL_TEXTURE_2D_ARRAY, selected by
// uLayer (float, cast to int - GpuProgramParameters has no int uniform
// helper). Proves layered FBO attach (glFramebufferTextureLayer) + sampling
// by index both work before any CSM logic exists.
in vec2 vUV;
out vec4 FragColor;

uniform sampler2DArray uArrayTex;
uniform float uLayer;

void main()
{
    FragColor = texture(uArrayTex, vec3(vUV, uLayer));
}
