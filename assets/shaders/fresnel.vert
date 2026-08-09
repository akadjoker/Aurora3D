
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 3) in vec2 aTexCoord;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;

uniform float uTime;
uniform float uTimeScale; // "time 0.05" auto-param scale
uniform float uScale;     // amount to scale the noise texture by
uniform float uScroll;    // amount by which to scroll the noise
uniform float uNoise;     // noise perturb as a factor of the time

uniform vec3 uCameraPosition;

out vec3 vNoiseCoord;
out vec4 vClipPos;
out vec3 vEyeDir;
out vec3 vNormal;

void main()
{
    vec4 worldPos = uModel * vec4(aPos, 1.0);
    vClipPos = uProj * uView * worldPos;
    gl_Position = vClipPos;

    float timeVal = uTime * uTimeScale;

    // Noise map coords
    vNoiseCoord.xy = (aTexCoord.xy + (timeVal * uScroll)) * uScale;
    vNoiseCoord.z = uNoise * timeVal;

    vEyeDir = normalize(worldPos.xyz - uCameraPosition);
    vNormal = mat3(uModel) * aNormal;
}
