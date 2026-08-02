in vec2 vUV;
uniform sampler2D uColorTex;
uniform float uAlphaCutoff;

void main()
{
    if (texture(uColorTex, vUV).a < uAlphaCutoff)
        discard;
}
