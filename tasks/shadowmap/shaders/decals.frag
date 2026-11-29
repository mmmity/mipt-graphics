#version 430

layout(binding = 1) uniform sampler2D gBufferNormal;
layout(binding = 2) uniform sampler2D gBufferMaterial;
layout(binding = 3) uniform sampler2D gBufferDepth;

layout(binding = 4) uniform LightingConstants {
    mat4 inverseProjView;
    vec4 lightPos;
    vec4 eye;
    vec4 lightColor;
} lighting;

layout(binding = 5) uniform sampler2D decalAlbedo[3];
layout(binding = 6) uniform sampler2D decalRoughness[3];
layout(binding = 7) uniform sampler2D decalHeight[3];

struct DecalInstance {
    mat4 decalToClip;
    mat4 worldToDecal;
    vec4 strength;
};

layout(binding = 8) readonly buffer DecalInstances {
    DecalInstance instances[];
};

layout(location = 0) flat in uint inInstance;

layout(location = 0) out vec4 outAlbedo;
layout(location = 1) out vec4 outNormal;
layout(location = 2) out vec4 outMaterial;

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

vec4 sampleDecal(sampler2D textures[3], vec2 uv)
{
    if (inInstance == 0u) {
        return texture(textures[0], uv);
    }
    if (inInstance == 1u) {
        return texture(textures[1], uv);
    }
    return texture(textures[2], uv);
}

vec2 heightTexelSize()
{
    if (inInstance == 0u) {
        return 1.0 / vec2(textureSize(decalHeight[0], 0));
    }
    if (inInstance == 1u) {
        return 1.0 / vec2(textureSize(decalHeight[1], 0));
    }
    return 1.0 / vec2(textureSize(decalHeight[2], 0));
}

void main() {
    vec2 inUV = gl_FragCoord.xy / vec2(textureSize(gBufferDepth, 0));
    DecalInstance decal = instances[inInstance];
    float depth = texture(gBufferDepth, inUV).r;
    if (depth <= 0.0 || decal.strength.x <= 0.0) {
        discard;
    }

    vec4 position = lighting.inverseProjView * vec4(inUV * 2.0 - 1.0, depth, 1.0);
    vec3 p = position.xyz / position.w;
    vec3 local = (decal.worldToDecal * vec4(p, 1.0)).xyz;
    if (any(greaterThan(abs(local), vec3(0.5)))) {
        discard;
    }

    vec2 uv = local.xz + 0.5;
    vec4 color = sampleDecal(decalAlbedo, uv);
    float alpha = color.a * decal.strength.x *
        (1.0 - smoothstep(0.4, 0.5, max(abs(local.x), abs(local.z))));
    outAlbedo = vec4(color.rgb, alpha * decal.strength.y);
    vec3 material = texture(gBufferMaterial, inUV).rgb;
    outMaterial = vec4(sampleDecal(decalRoughness, uv).r, material.gb, alpha * decal.strength.w);

    vec2 texelSize = heightTexelSize();
    float hL = sampleDecal(decalHeight, uv - vec2(texelSize.x, 0.0)).r;
    float hR = sampleDecal(decalHeight, uv + vec2(texelSize.x, 0.0)).r;
    float hD = sampleDecal(decalHeight, uv - vec2(0.0, texelSize.y)).r;
    float hU = sampleDecal(decalHeight, uv + vec2(0.0, texelSize.y)).r;
    float dhdx = (hR - hL) / (2.0 * texelSize.x);
    float dhdz = (hU - hD) / (2.0 * texelSize.y);

    vec3 n = decodeNormal(texture(gBufferNormal, inUV).rg);
    vec3 gradient = transpose(mat3(decal.worldToDecal)) * vec3(dhdx, 0.0, dhdz);
    gradient -= n * dot(n, gradient);
    vec3 normal = normalize(n - gradient);
    outNormal = vec4(encodeNormal(normal), 0.0, alpha * decal.strength.z);
}
