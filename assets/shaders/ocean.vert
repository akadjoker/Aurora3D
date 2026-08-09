// Port of Ogre's Ocean2GLSL.vert (tmp/Samples/Media/materials/programs/
// GLSL120/), originally NVIDIA's "Effective Water Simulation From Physical
// Models" (GPU Gems). Two summed sine waves displace Y and their derivatives
// build the tangent basis, so the bump map lands on the real wave slope.
//
// Adapted to Aurora's fixed contract: worldViewProj -> uProj*uView*uModel,
// eyePosition -> uCameraPosition, time -> uTime. GLSL120 attribute/varying
// become in/out.

layout(location = 0) in vec3 aPos;
layout(location = 3) in vec2 aTexCoord;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;

uniform vec3 uCameraPosition;
uniform float uTime;

uniform float uBumpScale;
uniform vec2 uTextureScale;
uniform vec2 uBumpSpeed;
uniform float uWaveFreq;
uniform float uWaveAmp;

out mat3 vRotMatrix; // tangent -> object space
out vec2 vBumpCoord0;
out vec2 vBumpCoord1;
out vec2 vBumpCoord2;
out vec3 vEyeVector;

struct Wave
{
    float freq;  // 2*PI / wavelength
    float amp;
    float phase; // speed * 2*PI / wavelength
    vec2 dir;
};

void main()
{
    const int NWAVES = 2;
    Wave wave[NWAVES];
    wave[0] = Wave(uWaveFreq, uWaveAmp, 0.5, vec2(-1.0, 0.0));
    wave[1] = Wave(3.0 * uWaveFreq, 0.33 * uWaveAmp, 1.7, vec2(-0.7, 0.7));

    vec4 P = vec4(aPos, 1.0);

    float ddx = 0.0, ddy = 0.0;
    for (int i = 0; i < NWAVES; ++i)
    {
        float angle = dot(wave[i].dir, P.xz) * wave[i].freq + uTime * wave[i].phase;
        P.y += wave[i].amp * sin(angle);
        // derivative of the wave, which is what tilts the normal
        float deriv = wave[i].freq * wave[i].amp * cos(angle);
        ddx -= deriv * wave[i].dir.x;
        ddy -= deriv * wave[i].dir.y;
    }

    vec3 T = normalize(vec3(1.0, ddy, 0.0)) * uBumpScale;
    vec3 B = normalize(vec3(0.0, ddx, 1.0)) * uBumpScale;
    vec3 N = normalize(vec3(ddx, 1.0, ddy));
    vRotMatrix = mat3(T, B, N);

    vec4 worldPos = uModel * P;
    gl_Position = uProj * uView * worldPos;

    // Three scrolling lookups at different scales/speeds, so the tiling of a
    // single normal map never reads as a repeat.
    vBumpCoord0 = aTexCoord * uTextureScale + uTime * uBumpSpeed;
    vBumpCoord1 = aTexCoord * uTextureScale * 2.0 + uTime * uBumpSpeed * 4.0;
    vBumpCoord2 = aTexCoord * uTextureScale * 4.0 + uTime * uBumpSpeed * 8.0;

    vEyeVector = worldPos.xyz - uCameraPosition;
}
