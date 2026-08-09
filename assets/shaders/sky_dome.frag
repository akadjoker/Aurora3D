// Equirectangular sky (Ogre's setSkyDome). The view ray is converted to
// spherical UVs; 0.15915494 is 1/(2*pi) and 0.31830989 is 1/pi.

in vec2 vUV;
out vec4 FragColor;

uniform mat4 uInvViewProj;
uniform vec3 uCameraPosition;
uniform sampler2D uSkyTex;

void main()
{
    vec2 ndc = vUV * 2.0 - 1.0;
    vec4 farPt = uInvViewProj * vec4(ndc, 1.0, 1.0);
    vec3 dir = normalize(farPt.xyz / farPt.w - uCameraPosition);
    vec2 uv = vec2(atan(dir.z, dir.x) * 0.15915494 + 0.5,
                   0.5 - asin(dir.y) * 0.31830989);
    FragColor = vec4(texture(uSkyTex, uv).rgb, 1.0);
}
