#version 430

layout(location = 0) in vec2 inPosition;

layout(location = 0) out vec2 outPosition;
layout(location = 1) flat out uint outInstance;

void main() {
    outPosition = inPosition;
    outInstance = gl_InstanceIndex;
}
