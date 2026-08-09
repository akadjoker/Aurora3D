in vec2 vUV;
in vec2 vUV2;
in vec3 vNormal;
in vec3 vWorldPos;

 
uniform vec4 uClipPlane;

 
uniform vec3 uAmbient;
uniform vec3 uDiffuse;
uniform vec3 uEmissive;
 
uniform sampler2D uColorTex;
uniform bool uUseColorTex;

 
uniform sampler2D uLightmapTex;
uniform bool uUseLightmapTex;


out vec4 FragColor;

void main()
{
    if (dot(uClipPlane.xyz, uClipPlane.xyz) > 0.0 &&
        dot(vWorldPos, uClipPlane.xyz) + uClipPlane.w < 0.0)
        discard;

    
    vec3 texColor = uUseColorTex ? texture(uColorTex, vUV).rgb : vec3(1.0);
    vec3 color = (uAmbient + uDiffuse) * texColor + uEmissive;
    if (uUseLightmapTex) color *= texture(uLightmapTex, vUV2).rgb;
    FragColor = vec4(color, 1.0);
}
