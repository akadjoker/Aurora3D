// GPU shadow volume extrusion.
// xyz = model-space position, w = 1.0 keep / 0.0 extrude to infinity.
// When w=1: projects the vertex normally (light cap, near side wall edge).
// When w=0: vec4(pos-lightPos, 0) projects as a homogeneous direction ->
//           maps to the far plane regardless of distance (infinite extrusion).
layout(location = 0) in vec4 aPosW;

uniform mat4 uProj;
uniform mat4 uView;
uniform mat4 uModel;
uniform vec3 uLightPos; // light position in model space

// z-fail's light cap is the caster's own front faces - coplanar with what
// the ambient pass already wrote to the depth buffer. Same reasoning as
// shadow_ambient.vert: apply uModel to the vertex first, then uProj*uView,
// so the depth comparison there is exact rather than off by a rounding step.
invariant gl_Position;

void main()
{
    vec3  pos  = aPosW.xyz;
    float keep = aPosW.w;

    vec4 homog = vec4(mix(pos - uLightPos, pos, keep), keep);
    vec4 worldPos = uModel * homog;
    gl_Position = uProj * uView * worldPos;
}
