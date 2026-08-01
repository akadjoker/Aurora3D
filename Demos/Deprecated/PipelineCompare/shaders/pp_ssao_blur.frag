
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uInputTex;
uniform vec3 uTexelSize; // .xy

void main()
{
    float result = 0.0;
    for (int x = -2; x < 2; ++x)
        for (int y = -2; y < 2; ++y)
            result += texture(uInputTex, vUV + vec2(float(x), float(y)) * uTexelSize.xy).r;
    result /= 16.0;
    FragColor = vec4(result, result, result, 1.0);
}
