in vec2 vUV;
out vec4 FragColor;

uniform sampler2D uAlbedoTex;
uniform sampler2D uNormalTex;
uniform sampler2D uDepthTex;
uniform mat4 uInvViewProj;

uniform vec3 uLightPosition;
uniform vec3 uLightColour;
uniform vec4 uLightAttenuation; // range, constant, linear, quadratic

void main()
{
    float depth = texture(uDepthTex, vUV).r;
    vec4 clip = vec4(vUV * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec4 worldPos4 = uInvViewProj * clip;
    vec3 worldPos = worldPos4.xyz / worldPos4.w;

    vec3 albedo = texture(uAlbedoTex, vUV).rgb;
    vec3 N = normalize(texture(uNormalTex, vUV).rgb);

    vec3 toLight = uLightPosition - worldPos;
    float dist = length(toLight);
    vec3 L = toLight / max(dist, 0.0001);

    float diff = max(dot(N, L), 0.0);
    float atten = 1.0 / max(uLightAttenuation.y + uLightAttenuation.z * dist + uLightAttenuation.w * dist * dist, 0.0001);

    FragColor = vec4(albedo * uLightColour * diff * atten, 1.0);
}
