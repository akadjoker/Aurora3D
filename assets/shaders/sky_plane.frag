// Sky plane (Ogre's setSkyPlane) - a flat cloud/ceiling layer at a fixed
// height. Ogre builds a real (optionally bowed) quad because it dates from
// fixed-function; here the view ray is intersected with the plane analytically
// instead, which gives a genuinely infinite layer with no seams, no segment
// count and no "poke through the edge of the quad" failure case.

in vec2 vUV;
out vec4 FragColor;

uniform mat4 uInvViewProj;
uniform vec3 uCameraPosition;
uniform sampler2D uSkyTex;
uniform float uPlaneHeight; // world Y of the layer
uniform float uPlaneTiling; // texture repeats per world unit

void main()
{
    vec2 ndc = vUV * 2.0 - 1.0;
    vec4 farPt = uInvViewProj * vec4(ndc, 1.0, 1.0);
    vec3 dir = normalize(farPt.xyz / farPt.w - uCameraPosition);

    // Rays going away from the plane never hit it: leave those pixels alone
    // rather than mirroring the layer onto the wrong half of the sky.
    float denom = dir.y;
    float toPlane = uPlaneHeight - uCameraPosition.y;
    if (abs(denom) < 1e-5 || (toPlane * denom) <= 0.0)
        discard;

    float t = toPlane / denom;
    vec3 hit = uCameraPosition + dir * t;
    vec3 texel = texture(uSkyTex, hit.xz * uPlaneTiling).rgb;

    // Fade out toward the horizon, where t explodes and the texture would
    // otherwise smear into an aliased mess.
    float fade = clamp(abs(denom) * 4.0, 0.0, 1.0);
    FragColor = vec4(texel, fade);
}
