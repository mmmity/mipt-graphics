#version 430

layout(vertices = 3) out;

struct Instance {
    vec4 positionHeight;
    vec4 widthDirection;
    vec4 colorDistance;
};

layout(binding = 0) readonly buffer Instances {
    Instance instances[];
};

layout(push_constant) uniform GrassPushConstants {
    mat4 projView;
    vec4 wind;
    float currentTime;
    float tessellationLevel;
    float tessellationDistance;
} pushConstant;

layout(location = 0) in vec2 inPosition[];
layout(location = 1) flat in uint inInstance[];

layout(location = 0) out vec2 outPosition[];
layout(location = 1) patch out uint outInstance;

void main() {
    outPosition[gl_InvocationID] = inPosition[gl_InvocationID];

    if (gl_InvocationID == 0) {
        outInstance = inInstance[0];
        float lodDistance = instances[inInstance[0]].colorDistance.w;
        float start = pushConstant.tessellationDistance;
        float level = mix(pushConstant.tessellationLevel, 1.0,
            smoothstep(start, start + 4.0, lodDistance));
        gl_TessLevelOuter[0] = level;
        gl_TessLevelOuter[1] = level;
        gl_TessLevelOuter[2] = level;
        gl_TessLevelInner[0] = level;
    }
}
