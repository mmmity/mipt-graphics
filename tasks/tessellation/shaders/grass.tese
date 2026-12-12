#version 430

layout(triangles, fractional_odd_spacing, ccw) in;

layout(location = 0) in vec2 inPosition[];
layout(location = 1) patch in uint inInstance;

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

layout(location = 0) out vec2 outUV;
layout(location = 1) out vec3 outNormal;
layout(location = 2) out vec3 outColor;

void main() {
    vec2 positionOnBlade = gl_TessCoord.x * inPosition[0] +
        gl_TessCoord.y * inPosition[1] + gl_TessCoord.z * inPosition[2];
    Instance instance = instances[inInstance];
    vec3 base = instance.positionHeight.xyz;
    float height = instance.positionHeight.w;
    float width = instance.widthDirection.x;
    vec3 side = vec3(instance.widthDirection.y, 0.0, instance.widthDirection.z);
    vec3 bend = vec3(instance.widthDirection.z, 0.0, -instance.widthDirection.y);
    float phase = dot(base.xz, pushConstant.wind.xy) + instance.widthDirection.w +
        pushConstant.currentTime * pushConstant.wind.w;
    float wave = 0.6 + 0.3 * sin(phase) + 0.1 * sin(phase * 2.0);
    vec3 wind = vec3(pushConstant.wind.x, 0.0, pushConstant.wind.y) * pushConstant.wind.z * wave;
    float t = positionOnBlade.y;
    vec3 position = base + side * positionOnBlade.x * width * (1.0 + t) +
        vec3(0.0, t * height, 0.0) +
        (bend * 0.2 + wind) * (height * t * t);
    vec3 tangent = vec3(0.0, 1.0, 0.0) + (bend * 0.2 + wind) * (2.0 * t);
    outNormal = normalize(cross(side, tangent));
    outColor = instance.colorDistance.rgb;
    outUV = vec2(positionOnBlade.x + 0.5, t);
    gl_Position = pushConstant.projView * vec4(position, 1.0);
}
