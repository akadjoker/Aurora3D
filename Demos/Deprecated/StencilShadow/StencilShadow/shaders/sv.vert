// Ogre-style GPU shadow volume extrusion.
// xyz = model-space position, w = 1.0 keep / 0.0 extrude to infinity.
// When w=1: projects the vertex normally (light cap, near side wall edge).
// When w=0: vec4(pos-lightPos, 0) projects as a homogeneous direction →
//           maps to the far plane regardless of distance (infinite extrusion).
layout(location = 0) in vec4 aPosW;

uniform mat4 uProj;
uniform mat4 uView;
uniform mat4 uModel;
uniform vec3 uLightPos; // light position in model space

void main()
{
    vec3  pos  = aPosW.xyz;
    float keep = aPosW.w;  // 1=keep, 0=extrude

    // mix: keep=1 → (pos, 1) normal point; keep=0 → (pos-lightPos, 0) direction
    vec4 homog = vec4(mix(pos - uLightPos, pos, keep), keep);
    gl_Position = uProj * uView * uModel * homog;
}
