#version 430

layout(binding = 0) uniform sampler2D hdrImage;
layout(binding = 1) readonly buffer Exposure {
    float value;
} exposure;
layout(binding = 2) uniform sampler3D colorLut;

layout(push_constant) uniform PushConstants {
    uint tonemappingEnabled;
    uint colorCorrectionEnabled;
} pc;

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outColor;

void main() {
    vec3 color = texture(hdrImage, inUV).rgb;
    if (pc.tonemappingEnabled != 0u) {
        color *= exposure.value;
        color = color / (1.0 + color);
    }
    float gamma = 2.2;
    color = pow(color, vec3(1.0 / gamma));
    if (pc.colorCorrectionEnabled != 0u) {
        color = mix(color, texture(colorLut, clamp(color, 0.0, 1.0)).rgb, 0.4);
    }
    outColor = vec4(color, 1.0);
}
