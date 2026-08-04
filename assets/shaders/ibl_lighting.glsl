uniform samplerCube uIrradianceMap;
uniform samplerCube uPrefilteredMap;
uniform samplerCube uEnvironmentMap;
uniform sampler2D uBRDFLUT;
uniform float uUseIBL;
uniform float uMaxReflectionLod;
uniform float uIBLIntensity;

vec3 Aurora_FresnelSchlickRoughness(float cosTheta, vec3 f0, float roughness)
{
    return f0 + (max(vec3(1.0 - roughness), f0) - f0) *
        pow(1.0 - clamp(cosTheta, 0.0, 1.0), 5.0);
}

vec3 Aurora_EvaluateIBL(vec3 albedo, float metallic, float roughness, float ao,
                        vec3 normal, vec3 viewDir)
{
    if (uUseIBL < 0.5) return vec3(0.0);
    vec3 f0 = mix(vec3(0.04), albedo, metallic);
    float ndotv = max(dot(normal, viewDir), 0.0);
    vec3 f = Aurora_FresnelSchlickRoughness(ndotv, f0, roughness);
    vec3 kd = (vec3(1.0) - f) * (1.0 - metallic);
    vec3 diffuse = texture(uIrradianceMap, normal).rgb * albedo;
    vec3 reflection = reflect(-viewDir, normal);
    vec3 prefiltered = textureLod(uPrefilteredMap, reflection,
                                  roughness * uMaxReflectionLod).rgb;
    vec2 brdf = texture(uBRDFLUT, vec2(ndotv, roughness)).rg;
    vec3 specular = prefiltered * (f * brdf.x + brdf.y);
    return (kd * diffuse + specular) * ao * uIBLIntensity;
}
