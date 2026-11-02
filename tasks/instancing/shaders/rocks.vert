#version 430

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUV;

struct Instance {
    mat4 model;
    vec4 color;
};

layout(binding = 0) readonly buffer Instances {
    Instance instances[];
};

layout(push_constant) uniform RockPushConstants {
    mat4 projView;
    vec4 lightPos;
    vec4 lightColor;
    vec4 eye;
} pushConstant;

layout(location = 0) out vec2 outUV;
layout(location = 1) out vec3 outWorldPos;
layout(location = 2) out vec3 outNormal;
layout(location = 3) out vec3 outColor;

void main() {
    Instance instance = instances[gl_InstanceIndex];
    vec4 position = instance.model * vec4(inPosition, 1.0);
    outWorldPos = position.xyz;
    outNormal = transpose(inverse(mat3(instance.model))) * inNormal;
    outUV = inUV;
    outColor = instance.color.rgb;
    gl_Position = pushConstant.projView * position;
}
