#version 430

layout(location = 0) out vec2 outUV;

void main() {
    vec2 xy;
    if (gl_VertexIndex == 0) {
        xy = vec2(-1, -1);
    } else if (gl_VertexIndex == 1) {
        xy = vec2(3, -1);
    } else {
        xy = vec2(-1, 3);
    }
    gl_Position = vec4(xy, 0, 1);
    outUV = xy * 0.5 + 0.5;
}
