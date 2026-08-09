// Port of Ogre's Ocean2GLSL.frag (NVIDIA, GPU Gems). Sums the normal map at
// three scales, reflects the eye ray off it into an environment cube map, and
// blends that against a shallow/deep water colour by a Fresnel term.

in mat3 vRotMatrix;
in vec2 vBumpCoord0;
in vec2 vBumpCoord1;
in vec2 vBumpCoord2;
in vec3 vEyeVector;

uniform sampler2D uNormalMap;
uniform samplerCube uEnvMap;

uniform vec3 uDeepColor;
uniform vec3 uShallowColor;
uniform vec3 uReflectionColor;
uniform float uReflectionAmount;
uniform float uReflectionBlur;
uniform float uWaterAmount;
uniform float uFresnelPower;
uniform float uFresnelBias;
uniform float uHdrMultiplier;

out vec4 FragColor;

void main()
{
    // Sum three taps so the single tiled normal map shows no repetition.
    vec3 t0 = texture(uNormalMap, vBumpCoord0).xyz * 2.0 - 1.0;
    vec3 t1 = texture(uNormalMap, vBumpCoord1).xyz * 2.0 - 1.0;
    vec3 t2 = texture(uNormalMap, vBumpCoord2).xyz * 2.0 - 1.0;
    vec3 N = normalize(vRotMatrix * (t0 + t1 + t2));

    vec3 E = normalize(vEyeVector);
    vec3 R = reflect(E, N);
    // Ogre flips Z for its cube-map convention; we keep the same handedness
    // as our own Sky cube (see sky_box.frag), which samples the ray directly.
    vec4 reflection = textureLod(uEnvMap, R, uReflectionBlur);
    // The original's "cheap hdr effect": brighten by the sample's own energy
    // so highlights in the sky blow out on the water.
    reflection.rgb *= (reflection.r + reflection.g + reflection.b) * uHdrMultiplier;

    float facing = 1.0 - dot(-E, N);
    float fresnel = clamp(uFresnelBias + pow(facing, uFresnelPower), 0.0, 1.0);

    vec3 waterColor = mix(uShallowColor, uDeepColor, facing) * uWaterAmount;
    vec3 reflected = mix(waterColor, reflection.rgb * uReflectionColor, fresnel) * uReflectionAmount;

    FragColor = vec4(waterColor + reflected, 1.0);
}
