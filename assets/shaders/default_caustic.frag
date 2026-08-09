in vec2 vUV;
in vec2 vUV2;
in vec3 vNormal;
in vec3 vWorldPos;

// Zero normal = no clipping (see RenderSystem::setClipPlane).
uniform vec4 uClipPlane;

uniform vec3 uAmbient;
uniform vec3 uDiffuse;
uniform vec3 uEmissive;

uniform sampler2D uColorTex;
uniform bool uUseColorTex;

// Second texture layer: a baked lightmap sampled on UV1 (Ogre's
// "tex_coord_set 1"), multiplied over the base texture. uUseLightmapTex is
// toggled by RenderSystem from whether a uLightmapTex unit is actually bound.
uniform sampler2D uLightmapTex;
uniform bool uUseLightmapTex;


 
uniform sampler2D uCausticTex;
uniform bool uUseCausticTex;

out vec4 FragColor;

void main()
{
    if (dot(uClipPlane.xyz, uClipPlane.xyz) > 0.0 &&
        dot(vWorldPos, uClipPlane.xyz) + uClipPlane.w < 0.0)
        discard;

    vec3 texColor = uUseColorTex ? texture(uColorTex, vUV).rgb : vec3(1.0);
    vec3 color = (uAmbient + uDiffuse) * texColor + uEmissive;
    if (uUseLightmapTex) color *= texture(uLightmapTex, vUV2).rgb;
    if (uUseCausticTex) color += texture(uCausticTex, vUV).rgb;
    FragColor = vec4(color, 1.0);
}
