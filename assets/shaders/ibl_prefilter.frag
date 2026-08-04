in vec2 vUV;
out vec4 FragColor;

uniform samplerCube uEnvironmentMap;
uniform vec3 uFaceForward;
uniform vec3 uFaceRight;
uniform vec3 uFaceUp;
uniform float uRoughness;
uniform float uEnvironmentResolution;

#pragma include "shaders/ibl_face_direction.glsl"
#pragma include "shaders/ibl_sampling.glsl"

void main()
{
    vec3 n = Aurora_IBLFaceDirection(vUV, uFaceForward, uFaceRight, uFaceUp);
    vec3 v = n;
    vec3 sum = vec3(0.0);
    float weight = 0.0;
    const uint SAMPLE_COUNT = 1024u;
    for (uint i = 0u; i < SAMPLE_COUNT; ++i)
    {
        vec3 h = Aurora_ImportanceSampleGGX(Aurora_Hammersley(i, SAMPLE_COUNT), n, uRoughness);
        vec3 l = normalize(2.0 * dot(v, h) * h - v);
        float ndotl = max(dot(n, l), 0.0);
        if (ndotl > 0.0)
        {
            float ndoth = max(dot(n, h), 0.0);
            float hdotv = max(dot(h, v), 0.0);
            float a = max(uRoughness * uRoughness, 0.002025);
            float a2 = a * a;
            float denom = ndoth * ndoth * (a2 - 1.0) + 1.0;
            float d = a2 / max(AURORA_IBL_PI * denom * denom, 1e-5);
            float pdf = max(d * ndoth / max(4.0 * hdotv, 1e-5), 1e-5);
            float texelSolidAngle = 4.0 * AURORA_IBL_PI /
                (6.0 * uEnvironmentResolution * uEnvironmentResolution);
            float sampleSolidAngle = 1.0 / (float(SAMPLE_COUNT) * pdf);
            float mip = uRoughness <= 0.001 ? 0.0 :
                0.5 * log2(sampleSolidAngle / texelSolidAngle);
            sum += textureLod(uEnvironmentMap, l, max(mip, 0.0)).rgb * ndotl;
            weight += ndotl;
        }
    }
    FragColor = vec4(sum / max(weight, 1e-4), 1.0);
}
