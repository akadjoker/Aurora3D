layout(location = 0) in vec3 aPos;
layout(location = 3) in vec2 aTexCoord;
uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
out vec2 vUV;

// Must produce bit-identical depth to shadow_lit.vert: that pass redraws
// this same geometry and depth-tests LEQUAL against what this pass wrote.
// Float matrix multiply isn't associative, so the expression below has to
// stay character-for-character the same in both shaders (uModel applied to
// the vertex first, then uProj*uView) - writing it as
// "uProj * uView * uModel * vec4(aPos,1.0)" here instead rounds slightly
// differently and makes the lit pass fail its depth test in bands.
invariant gl_Position;

void main()
{
    vUV = aTexCoord;
    vec4 worldPos = uModel * vec4(aPos, 1.0);
    gl_Position = uProj * uView * worldPos;
}
