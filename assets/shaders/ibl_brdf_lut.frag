in vec2 vUV;
out vec4 FragColor;

#pragma include "shaders/ibl_sampling.glsl"

float GeometrySchlickGGXIBL(float ndotv, float roughness)
{
    float a = roughness;
    float k = (a * a) * 0.5;
    return ndotv / max(ndotv * (1.0 - k) + k, 1e-5);
}

void main()
{
    float ndotv = clamp(vUV.x, 0.001, 1.0);
    float roughness = clamp(vUV.y, 0.0, 1.0);
    vec3 v = vec3(sqrt(max(0.0, 1.0 - ndotv * ndotv)), 0.0, ndotv);
    vec3 n = vec3(0.0, 0.0, 1.0);
    float a = 0.0;
    float b = 0.0;
    const uint SAMPLE_COUNT = 1024u;
    for (uint i = 0u; i < SAMPLE_COUNT; ++i)
    {
        vec3 h = Aurora_ImportanceSampleGGX(Aurora_Hammersley(i, SAMPLE_COUNT), n, roughness);
        vec3 l = normalize(2.0 * dot(v, h) * h - v);
        float ndotl = max(l.z, 0.0);
        float ndoth = max(h.z, 0.0);
        float vdotH = max(dot(v, h), 0.0);
        if (ndotl > 0.0)
        {
            float g = GeometrySchlickGGXIBL(ndotv, roughness) *
                      GeometrySchlickGGXIBL(ndotl, roughness);
            float gVis = (g * vdotH) / max(ndoth * ndotv, 1e-5);
            float fc = pow(1.0 - vdotH, 5.0);
            a += (1.0 - fc) * gVis;
            b += fc * gVis;
        }
    }
    FragColor = vec4(a / float(SAMPLE_COUNT), b / float(SAMPLE_COUNT), 0.0, 1.0);
}
