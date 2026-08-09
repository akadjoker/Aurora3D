// Cubemap sky (Ogre's setSkyBox). Same view-ray reconstruction as every
// other sky mode - no box geometry, just a direction lookup.

in vec2 vUV;
out vec4 FragColor;

uniform mat4 uInvViewProj;
uniform vec3 uCameraPosition;
uniform samplerCube uSkyTex;

void main()
{
    vec2 ndc = vUV * 2.0 - 1.0;
    vec4 farPt = uInvViewProj * vec4(ndc, 1.0, 1.0);
    vec3 dir = normalize(farPt.xyz / farPt.w - uCameraPosition);
    FragColor = vec4(texture(uSkyTex, dir).rgb, 1.0);
}
