#version 430

layout(binding = 0) uniform sampler2D heightMap;

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outAlbedo;
layout(location = 1) out vec2 outNormal;
layout(location = 2) out vec4 outMaterial;

layout(set = 0, binding = 1) uniform sampler2D sandAlbedo;
layout(set = 0, binding = 2) uniform sampler2D sandRoughness;

layout(set = 0, binding = 4) uniform sampler2D grassAlbedo;
layout(set = 0, binding = 5) uniform sampler2D grassRoughness;

layout(set = 0, binding = 7) uniform sampler2D rockAlbedo;
layout(set = 0, binding = 8) uniform sampler2D rockRoughness;

layout(set = 0, binding = 10) uniform sampler2D snowAlbedo;
layout(set = 0, binding = 11) uniform sampler2D snowRoughness;

layout(push_constant) uniform Lighting {
  mat4 mProjView;
  float materialMipLevel;
} lighting;

vec2 encodeNormal(vec3 normal)
{
  normal /= abs(normal.x) + abs(normal.y) + abs(normal.z);
  if (normal.z < 0.0) {
      normal.xy = (1.0 - abs(normal.yx)) * (step(vec2(0.0), normal.xy) * 2.0 - 1.0);
  }
  return normal.xy * 0.5 + 0.5;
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

  vec3 grass_albedo = textureLod(grassAlbedo, uv, lighting.materialMipLevel).rgb;
  float grass_roughness = textureLod(grassRoughness, uv, lighting.materialMipLevel).r;

  vec3 rock_albedo = textureLod(rockAlbedo, uv, lighting.materialMipLevel).rgb;
  float rock_roughness = textureLod(rockRoughness, uv, lighting.materialMipLevel).r;

  vec3 snow_albedo = textureLod(snowAlbedo, uv, lighting.materialMipLevel).rgb;
  float snow_roughness = textureLod(snowRoughness, uv, lighting.materialMipLevel).r;

  float sandWeight  = 1.0 - smoothstep(0.28, 0.32, heightMapH);
  float grassWeight = smoothstep(0.28, 0.32, heightMapH) * (1.0 - smoothstep(0.58, 0.62, heightMapH));
  float rockWeight  = smoothstep(0.58, 0.62, heightMapH) * (1.0 - smoothstep(0.84, 0.88, heightMapH));
  float snowWeight  = smoothstep(0.84, 0.88, heightMapH);

  vec4 weights = vec4(sandWeight, grassWeight, rockWeight, snowWeight);
  weights /= dot(weights, vec4(1));
  
  vec3 albedo = sand_albedo * weights.r + grass_albedo * weights.g + rock_albedo * weights.b + snow_albedo * weights.a;
  float roughness = sand_roughness * weights.r + grass_roughness * weights.g + rock_roughness * weights.b + snow_roughness * weights.a;
  outAlbedo = vec4(albedo, 1.0);
  outNormal = encodeNormal(normal);
  outMaterial = vec4(roughness, 0.0, 1.0, 1.0);
}
