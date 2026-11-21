#version 430

layout(binding = 0) uniform sampler2D heightMap;

layout(push_constant) uniform TerrainPushConstants {
    mat4 mProjView;
    vec3 lightPos;
    vec3 eye;
    vec3 lightColor;
    float materialMipLevel;
} pushConstant;

layout(location = 0) out vec2 outUV;
layout(location = 1) out vec3 inWorldPos;

const int gridSize = 256;

const vec2 corners[6] = vec2[](
    vec2(0.0, 0.0),
    vec2(0.0, 1.0),
    vec2(1.0, 0.0),

    vec2(1.0, 0.0),
    vec2(0.0, 1.0),
    vec2(1.0, 1.0)
);

void main() {
    int cell = gl_VertexIndex / 6;
    int vertex = gl_VertexIndex % 6;

    int cellx = cell % gridSize;
    int cellz = cell / gridSize;

    vec2 cell_pos = vec2(cellx, cellz);
    vec2 uv = (cell_pos + corners[vertex]) / float(gridSize);

    float height = texture(heightMap, uv).r;

    vec3 position = vec3(
        uv.x * 10.0 - 5.0,
        height,
        uv.y * 10.0 - 5.0 
    );

    inWorldPos = position;

    gl_Position = pushConstant.mProjView * vec4(position, 1.0);
    outUV = uv;
}
