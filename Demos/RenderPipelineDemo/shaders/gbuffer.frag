in vec3 vNormal;

uniform vec3 uAlbedo;

// MRT: attachment 0 = albedo, attachment 1 = world-space normal.
layout(location = 0) out vec4 outAlbedo;
layout(location = 1) out vec4 outNormal;

void main()
{
    outAlbedo = vec4(uAlbedo, 1.0);
    outNormal = vec4(normalize(vNormal), 0.0);
}
