
// GPU Gems 3 Ch.13 - volumetric light scattering as post-process.
// Steps from the current pixel toward the light's screen-space position,
// sampling the occluder mask (black=blocked, white=sky).  The accumulated
// "sky visibility" drives the shaft brightness, composited additively over
// the HDR scene before inline ACES tonemap.
in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uSceneTex;
uniform sampler2D uOccluderTex;
uniform vec2  uLightScreenPos; // [0,1] screen position of the light source
uniform float uExposure;       // overall shaft brightness multiplier
uniform float uDecay;          // per-sample brightness falloff (0.95-0.99)
uniform float uDensity;        // step-size scale toward light (0.7-1.0)
uniform float uWeight;         // per-sample contribution (0.01-0.03)
uniform vec3  uLightColor;     // shaft tint (e.g. warm sun yellow)

const int NUM_SAMPLES = 100;

void main()
{
    vec2 tc    = vUV;
    vec2 delta = (tc - uLightScreenPos) * (uDensity / float(NUM_SAMPLES));
    float decay  = 1.0;
    float bright = 0.0;

    for (int i = 0; i < NUM_SAMPLES; ++i)
    {
        tc -= delta;
        bright += texture(uOccluderTex, clamp(tc, 0.001, 0.999)).r * decay * uWeight;
        decay *= uDecay;
    }

    vec3 color = texture(uSceneTex, vUV).rgb + uLightColor * bright * uExposure;

    // Narkowicz ACES + gamma inline (avoids a separate tonemap pass)
    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    color = clamp((color * (a * color + b)) / (color * (c * color + d) + e), 0.0, 1.0);
    color = pow(color, vec3(1.0 / 2.2));

    FragColor = vec4(color, 1.0);
}
