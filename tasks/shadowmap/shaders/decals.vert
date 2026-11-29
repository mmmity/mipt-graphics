#version 430

struct DecalInstance {
    mat4 decalToClip;
    mat4 worldToDecal;
    vec4 strength;
};

layout(binding = 8) readonly buffer DecalInstances {
    DecalInstance instances[];
};

layout(location = 0) flat out uint outInstance;

const vec3 vertices[8] = vec3[](
    vec3(-0.5, -0.5, -0.5),
    vec3(0.5, -0.5, -0.5),
    vec3(0.5, 0.5, -0.5),
    vec3(-0.5, 0.5, -0.5),
    vec3(-0.5, -0.5, 0.5),
    vec3(0.5, -0.5, 0.5),
    vec3(0.5, 0.5, 0.5),
    vec3(-0.5, 0.5, 0.5)
);

const int indices[36] = int[](
    0, 2, 1, 0, 3, 2,
    4, 5, 6, 4, 6, 7,
    0, 4, 7, 0, 7, 3,
    1, 2, 6, 1, 6, 5,
    0, 1, 5, 0, 5, 4,
    3, 7, 6, 3, 6, 2
);

void main() {
    outInstance = uint(gl_InstanceIndex);
    gl_Position = instances[outInstance].decalToClip * vec4(vertices[indices[gl_VertexIndex]], 1.0);
}
