
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uInputTex;
uniform vec3 uTexelSize; // .xy used, .z padding (engine only ships vec3/vec4 named constants)
uniform vec3 uDirection; // (1,0,0) horizontal pass, (0,1,0) vertical pass

void main()
{
    float weights[5] = float[](0.2270270270, 0.1945945946, 0.1216216216, 0.0540540541, 0.0162162162);

    vec3 result = texture(uInputTex, vUV).rgb * weights[0];
    for (int i = 1; i < 5; ++i)
    {
        vec2 offset = uDirection.xy * uTexelSize.xy * float(i) * 1.5;
        result += texture(uInputTex, vUV + offset).rgb * weights[i];
        result += texture(uInputTex, vUV - offset).rgb * weights[i];
    }
    FragColor = vec4(result, 1.0);
}
