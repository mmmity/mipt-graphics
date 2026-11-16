#version 430

const float M_PI = 3.14159265358979323846264338327950288;

layout(binding = 0) uniform sampler2D heightMap;

layout(location = 0) in vec2 inUV;
layout(location = 1) in vec3 inWorldPos;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 1) uniform sampler2D sandAlbedo;
layout(set = 0, binding = 2) uniform sampler2D sandRoughness;
layout(set = 0, binding = 3) uniform sampler2D sandHeight;

layout(set = 0, binding = 4) uniform sampler2D grassAlbedo;
layout(set = 0, binding = 5) uniform sampler2D grassRoughness;
layout(set = 0, binding = 6) uniform sampler2D grassHeight;

layout(set = 0, binding = 7) uniform sampler2D rockAlbedo;
layout(set = 0, binding = 8) uniform sampler2D rockRoughness;
layout(set = 0, binding = 9) uniform sampler2D rockHeight;

layout(set = 0, binding = 10) uniform sampler2D snowAlbedo;
layout(set = 0, binding = 11) uniform sampler2D snowRoughness;
layout(set = 0, binding = 12) uniform sampler2D snowHeight;

layout(push_constant) uniform Lighting {
  mat4 mProjView;
  vec3 lightPos;
  vec3 eye;
  vec3 lightColor;
  float materialMipLevel;
} lighting;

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

void main() { 
  vec2 texelSize = 1.0 / vec2(1024, 1024);

  float heightMapH = texture(heightMap, inUV).r;
  float hL = texture(heightMap, inUV - vec2(texelSize.x, 0.0)).r;
  float hR = texture(heightMap, inUV + vec2(texelSize.x, 0.0)).r;
  float hD = texture(heightMap, inUV - vec2(0.0, texelSize.y)).r;
  float hU = texture(heightMap, inUV + vec2(0.0, texelSize.y)).r;

  float distance = 10.0 / 1023.0;
  float dhdx = (hR - hL) / (2.0 * distance);
  float dhdz = (hU - hD) / (2.0 * distance);

  vec3 normal = normalize(vec3(-dhdx, 1.0, -dhdz));
  //vec3 normal = vec3(0.0, 1.0, 0.0);
  vec2 uv = inUV;

  vec3 sand_albedo = textureLod(sandAlbedo, uv, lighting.materialMipLevel).rgb;
  float sand_roughness = textureLod(sandRoughness, uv, lighting.materialMipLevel).r;
  float sand_height = textureLod(sandHeight, uv, lighting.materialMipLevel).r;

  vec3 grass_albedo = textureLod(grassAlbedo, uv, lighting.materialMipLevel).rgb;
  float grass_roughness = textureLod(grassRoughness, uv, lighting.materialMipLevel).r;
  float grass_height = textureLod(grassHeight, uv, lighting.materialMipLevel).r;

  vec3 rock_albedo = textureLod(rockAlbedo, uv, lighting.materialMipLevel).rgb;
  float rock_roughness = textureLod(rockRoughness, uv, lighting.materialMipLevel).r;
  float rock_height = textureLod(rockHeight, uv, lighting.materialMipLevel).r;

  vec3 snow_albedo = textureLod(snowAlbedo, uv, lighting.materialMipLevel).rgb;
  float snow_roughness = textureLod(snowRoughness, uv, lighting.materialMipLevel).r;
  float snow_height = textureLod(snowHeight, uv, lighting.materialMipLevel).r;

  float sandWeight  = 1.0 - smoothstep(0.28, 0.32, heightMapH);
  float grassWeight = smoothstep(0.28, 0.32, heightMapH) * (1.0 - smoothstep(0.58, 0.62, heightMapH));
  float rockWeight  = smoothstep(0.58, 0.62, heightMapH) * (1.0 - smoothstep(0.84, 0.88, heightMapH));
  float snowWeight  = smoothstep(0.84, 0.88, heightMapH);

  vec4 weights = vec4(sandWeight, grassWeight, rockWeight, snowWeight);
  weights /= dot(weights, vec4(1));
  
  vec3 albedo = sand_albedo * weights.r + grass_albedo * weights.g + rock_albedo * weights.b + snow_albedo * weights.a;
  float roughness = sand_roughness * weights.r + grass_roughness * weights.g + rock_roughness * weights.b + snow_roughness * weights.a;
  float height = sand_height * weights.r + grass_height * weights.g + rock_height * weights.b + snow_height * weights.a;

  vec3 p = inWorldPos;

  vec3 l = normalize(lighting.lightPos - p);
  vec3 n = normal;
  vec3 w = normalize(lighting.eye - p);
  vec3 h = normalize(w + l);

  float nw = max(0.0, dot(n, w));
  float nl = max(0.0, dot(n, l));
  float nh = max(0.0, dot(n, h));
  float hl = max(0.0, dot(h, l));
  float wh = max(0.0, dot(h, w));

  vec3 baseColor = albedo;
  vec2 rm = vec2(roughness, height);

  vec3 F0 = mix(vec3(0.04), baseColor, rm.g);
  vec3 specFresnel = fresnel(F0, wh);
  vec3 spec = cookTorrance(nl, nw, nh, wh, specFresnel, rm.r) * nl / max (0.001, 4.0 * nl * nw);
  vec3 diff = (vec3(1.0) - specFresnel) * nl / M_PI;
  float gamma = 2.2;

  outColor = pow(vec4((diff * mix(baseColor, vec3(0.0), rm.g) + spec) * lighting.lightColor, 1.0), vec4(1.0 / gamma));
}
