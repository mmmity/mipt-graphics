#version 430

layout(binding = 0) uniform sampler2D gBufferAlbedo;
layout(binding = 1) uniform sampler2D gBufferNormal;
layout(binding = 3) uniform sampler2D gBufferDepth;

layout(binding = 4) uniform LightingConstants {
    mat4 inverseProjView;
    vec4 lightPos;
    vec4 eye;
    vec4 lightColor;
} lighting;

layout(binding = 5) uniform sampler2D decalAlbedo;
layout(binding = 6) uniform sampler2D decalRoughness;
layout(binding = 7) uniform sampler2D decalHeight;

layout(push_constant) uniform DecalPushConstants {
    mat4 worldToDecal;
    vec4 strength;
} decal;

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outAlbedo;
layout(location = 1) out vec4 outNormal;

vec2 encodeNormal(vec3 normal)
{
    normal /= abs(normal.x) + abs(normal.y) + abs(normal.z);
    if (normal.z < 0.0) {
        normal.xy = (1.0 - abs(normal.yx)) * (step(vec2(0.0), normal.xy) * 2.0 - 1.0);
    }
    return normal.xy * 0.5 + 0.5;
}

vec3 decodeNormal(vec2 encoded)
{
    vec2 xy = encoded * 2.0 - 1.0;
    vec3 normal = vec3(xy, 1.0 - abs(xy.x) - abs(xy.y));
    if (normal.z < 0.0) {
        normal.xy = (1.0 - abs(normal.yx)) * (step(vec2(0.0), normal.xy) * 2.0 - 1.0);
    }
    return normalize(normal);
}

void main() {
    outAlbedo = texture(gBufferAlbedo, inUV);
    outNormal = texture(gBufferNormal, inUV);
    float depth = texture(gBufferDepth, inUV).r;
    if (depth >= 1.0 || decal.strength.x <= 0.0) {
        return;
    }

    vec4 position = lighting.inverseProjView * vec4(inUV * 2.0 - 1.0, depth, 1.0);
    vec3 p = position.xyz / position.w;
    vec3 local = (decal.worldToDecal * vec4(p, 1.0)).xyz;
    if (any(greaterThan(abs(local), vec3(0.5)))) {
        return;
    }

    vec2 uv = local.xz + 0.5;
    vec4 color = texture(decalAlbedo, uv);
    float alpha = color.a * decal.strength.x *
        (1.0 - smoothstep(0.4, 0.5, max(abs(local.x), abs(local.z))));
    outAlbedo.rgb = mix(outAlbedo.rgb, color.rgb, alpha * decal.strength.y);
    outNormal.b = mix(outNormal.b, texture(decalRoughness, uv).r, alpha * decal.strength.w);

    vec2 texelSize = 1.0 / vec2(textureSize(decalHeight, 0));
    float hL = texture(decalHeight, uv - vec2(texelSize.x, 0.0)).r;
    float hR = texture(decalHeight, uv + vec2(texelSize.x, 0.0)).r;
    float hD = texture(decalHeight, uv - vec2(0.0, texelSize.y)).r;
    float hU = texture(decalHeight, uv + vec2(0.0, texelSize.y)).r;
    float dhdx = (hR - hL) / (2.0 * texelSize.x);
    float dhdz = (hU - hD) / (2.0 * texelSize.y);

    vec3 n = decodeNormal(outNormal.rg);
    vec3 gradient = transpose(mat3(decal.worldToDecal)) * vec3(dhdx, 0.0, dhdz);
    gradient -= n * dot(n, gradient);
    vec3 normal = normalize(n - gradient);
    outNormal.rg = encodeNormal(normalize(mix(n, normal, alpha * decal.strength.z)));
}
