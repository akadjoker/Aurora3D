in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
uniform sampler2D uColorTex;
uniform int uLightCount;
uniform vec3 uLightPos;
uniform vec3 uLightColor;
out vec4 FragColor;
void main()
{
    // Diffuse contribution only - the ambient term is already in the frame
    // buffer from the ambient pass (see shadow_ambient.frag). This pass is
    // additively blended once per light, masked by that light's own
    // stencil volume, so it must not add ambient again per light.
    vec3 texColor = texture(uColorTex, vUV).rgb;
    vec3 diffuse = vec3(0.0);
    if (uLightCount > 0)
    {
        vec3 n = normalize(vNormal);
        vec3 l = normalize(uLightPos - vWorldPos);
        float ndl = max(dot(n, l), 0.0);
        diffuse = texColor * uLightColor * ndl;
    }
    FragColor = vec4(diffuse, 1.0);
}
