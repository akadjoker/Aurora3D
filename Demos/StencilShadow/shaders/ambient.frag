
in vec3 vNormal;
out vec4 FragColor;

uniform vec3 uAlbedo;

void main()
{
    FragColor = vec4(uAlbedo * 0.08, 1.0); // dark ambient only
}
