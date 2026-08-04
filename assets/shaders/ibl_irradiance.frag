in vec2 vUV;
out vec4 FragColor;

uniform samplerCube uEnvironmentMap;
uniform vec3 uFaceForward;
uniform vec3 uFaceRight;
uniform vec3 uFaceUp;

#pragma include "shaders/ibl_face_direction.glsl"

void main()
{
    const float PI = 3.14159265359;
    vec3 n = Aurora_IBLFaceDirection(vUV, uFaceForward, uFaceRight, uFaceUp);
    vec3 up = abs(n.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    vec3 right = normalize(cross(up, n));
    up = cross(n, right);
    vec3 irradiance = vec3(0.0);
    float samples = 0.0;
    const float delta = 0.1;
    for (float phi = 0.0; phi < 2.0 * PI; phi += delta)
    {
        for (float theta = 0.0; theta < 0.5 * PI; theta += delta)
        {
            vec3 tangentSample = vec3(sin(theta) * cos(phi),
                                      sin(theta) * sin(phi), cos(theta));
            vec3 sampleDir = tangentSample.x * right + tangentSample.y * up + tangentSample.z * n;
            irradiance += texture(uEnvironmentMap, sampleDir).rgb * cos(theta) * sin(theta);
            samples += 1.0;
        }
    }
    FragColor = vec4(PI * irradiance / max(samples, 1.0), 1.0);
}
