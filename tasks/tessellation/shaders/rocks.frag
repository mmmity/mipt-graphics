#version 430

layout(binding = 1) uniform sampler2D albedo;
layout(binding = 2) uniform sampler2D roughnessMetallic;

layout(location = 0) in vec2 inUV;
layout(location = 2) in vec3 inNormal;
layout(location = 3) in vec3 inColor;
layout(location = 0) out vec4 outAlbedo;
layout(location = 1) out vec2 outNormal;
layout(location = 2) out vec4 outMaterial;

vec2 encodeNormal(vec3 normal)
{
    normal /= abs(normal.x) + abs(normal.y) + abs(normal.z);
    if (normal.z < 0.0) {
        normal.xy = (1.0 - abs(normal.yx)) * (step(vec2(0.0), normal.xy) * 2.0 - 1.0);
    }
    return normal.xy * 0.5 + 0.5;
}

void main() {
    vec3 material = texture(roughnessMetallic, inUV).rgb;
    outAlbedo = vec4(texture(albedo, inUV).rgb * inColor, 1.0);
    outNormal = encodeNormal(normalize(inNormal));
    outMaterial = vec4(clamp(material.g, 0.045, 1.0), material.b, material.r, 1.0);
}
