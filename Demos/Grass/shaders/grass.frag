
in vec3 vNormal;
in vec2 vTexCoord;
in float vHeight;

uniform sampler2D uDiffuseMap;
uniform vec3 uLightDir;
uniform vec3 uLightColour;

out vec4 FragColor;

void main()
{
    vec4 texColor = texture(uDiffuseMap, vTexCoord);

    // Alpha-tested cutout: the blade texture is a quad with a grass-shaped
    // alpha channel (gras_02.png) - reject anything outside the silhouette
    // instead of blending, same technique as Ogre's GrassFp.glsl.
    if (texColor.a < 0.5)
        discard;

    // Grass is a pair of intersecting flat quads, so a fixed "up" normal
    // would go dark from the back - abs() lights both sides the same,
    // matching Ogre's grass_vp (abs(dot(normal, light))).
    vec3 N = normalize(vNormal);
    vec3 L = normalize(-uLightDir);
    float diff = abs(dot(N, L));

    vec3 ambient = vec3(0.05, 0.07, 0.04);
    vec3 color = texColor.rgb * (ambient + uLightColour * (diff + 0.15));

    FragColor = vec4(color, 1.0);
}
