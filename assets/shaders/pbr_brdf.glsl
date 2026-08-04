#ifndef AURORA_PBR_BRDF_GLSL
#define AURORA_PBR_BRDF_GLSL

const float AURORA_PI = 3.14159265359;

float Aurora_DistributionGGX(vec3 n, vec3 h, float roughness)
{
    float a = roughness * roughness;
    float a2 = a * a;
    float ndoth = max(dot(n, h), 0.0);
    float d = ndoth * ndoth * (a2 - 1.0) + 1.0;
    return a2 / max(AURORA_PI * d * d, 1e-5);
}

float Aurora_GeometrySchlickGGX(float ndotv, float roughness)
{
    float r = roughness + 1.0;
    float k = (r * r) * 0.125;
    return ndotv / max(ndotv * (1.0 - k) + k, 1e-5);
}

float Aurora_GeometrySmith(vec3 n, vec3 v, vec3 l, float roughness)
{
    return Aurora_GeometrySchlickGGX(max(dot(n, v), 0.0), roughness) *
           Aurora_GeometrySchlickGGX(max(dot(n, l), 0.0), roughness);
}

vec3 Aurora_FresnelSchlick(float cosTheta, vec3 f0)
{
    return f0 + (1.0 - f0) * pow(1.0 - clamp(cosTheta, 0.0, 1.0), 5.0);
}

vec3 Aurora_EvaluateDirectPBR(vec3 albedo, float metallic, float roughness,
                              vec3 n, vec3 v, vec3 l, vec3 radiance)
{
    metallic = clamp(metallic, 0.0, 1.0);
    roughness = clamp(roughness, 0.045, 1.0);
    vec3 h = normalize(v + l);
    float ndotl = max(dot(n, l), 0.0);
    float ndotv = max(dot(n, v), 0.0);
    if (ndotl <= 0.0 || ndotv <= 0.0) return vec3(0.0);

    vec3 f0 = mix(vec3(0.04), albedo, metallic);
    vec3 f = Aurora_FresnelSchlick(max(dot(h, v), 0.0), f0);
    float d = Aurora_DistributionGGX(n, h, roughness);
    float g = Aurora_GeometrySmith(n, v, l, roughness);
    vec3 specular = (d * g * f) / max(4.0 * ndotv * ndotl, 1e-4);

    vec3 kd = (vec3(1.0) - f) * (1.0 - metallic);
    vec3 diffuse = kd * albedo / AURORA_PI;
    return (diffuse + specular) * radiance * ndotl;
}

#endif
