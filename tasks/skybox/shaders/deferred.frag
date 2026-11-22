#version 430

const float M_PI = 3.14159265358979323846264338327950288;

layout(binding = 0) uniform sampler2D gBufferAlbedo;
layout(binding = 1) uniform sampler2D gBufferNormal;
layout(binding = 3) uniform sampler2D gBufferDepth;
layout(binding = 5) uniform samplerCube skyMap;

layout(binding = 4) uniform LightingConstants {
    mat4 inverseProjView;
    vec4 lightPos;
    vec4 eye;
    vec4 lightColor;
} lighting;

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outColor;

vec3 fresnel(vec3 f0, float product)
{
  product = clamp(product, 0.0, 1.0);
  return mix (f0, vec3(1.0), pow(1.0 - product, 5.0));
}

float ggx(float roughness, float ndh)
{
  float m  = roughness * roughness;
  float m2 = m * m;
  float d  = (m2 - 1.0) * ndh * ndh + 1.0;
  
  return m2 / (M_PI * d * d);
}

float neumann(float nl, float nv)
{
  return nl * nv / max(nl, nv);
}

vec3 cookTorrance(float nl, float nv, float nh, float vh, vec3 f0, float roughness)
{
  float d = ggx(roughness, nh);
  float g = neumann(nl, nv);

  return f0 * d * g;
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
    float depth = texture(gBufferDepth, inUV).r;
    if (depth >= 1.0) {
        vec4 position = lighting.inverseProjView * vec4(inUV * 2.0 - 1.0, 1.0, 1.0);
        vec3 rayDir = normalize(position.xyz / position.w - lighting.eye.xyz);
        vec3 color = texture(skyMap, rayDir).rgb;
        float gamma = 2.2;
        outColor = pow(vec4(color, 1.0), vec4(1.0 / gamma));
        return;
    }

    vec4 position = lighting.inverseProjView * vec4(inUV * 2.0 - 1.0, depth, 1.0);
    vec3 p = position.xyz / position.w;
    vec4 normalMaterial = texture(gBufferNormal, inUV);
    vec3 n = decodeNormal(normalMaterial.rg);
    vec3 baseColor = texture(gBufferAlbedo, inUV).rgb;
    vec2 rm = normalMaterial.ba;

    vec3 l = normalize(lighting.lightPos.xyz - p);
    vec3 w = normalize(lighting.eye.xyz - p);
    vec3 h = normalize(w + l);
    float nw = max(0.0, dot(n, w));
    float nl = max(0.0, dot(n, l));
    float nh = max(0.0, dot(n, h));
    float wh = max(0.0, dot(h, w));

    vec3 F0 = mix(vec3(0.04), baseColor, rm.g);
    vec3 specFresnel = fresnel(F0, wh);
    vec3 spec = cookTorrance(nl, nw, nh, wh, specFresnel, rm.r) * nl / max (0.001, 4.0 * nl * nw);
    vec3 diff = (vec3(1.0) - specFresnel) * nl / M_PI;
    float gamma = 2.2;
    outColor = pow(vec4((diff * mix(baseColor, vec3(0.0), rm.g) + spec) * lighting.lightColor.rgb, 1.0), vec4(1.0 / gamma));
}
