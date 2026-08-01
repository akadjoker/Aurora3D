
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uInputTex;
uniform float uExposure;

// Narkowicz ACES filmic fit - the same curve most engines default to.
vec3 acesFilm(vec3 x)
{
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main()
{
    vec3 hdr = texture(uInputTex, vUV).rgb * uExposure;
    vec3 mapped = acesFilm(hdr);
    mapped = pow(mapped, vec3(1.0 / 2.2)); // linear -> sRGB
    FragColor = vec4(mapped, 1.0);
}
