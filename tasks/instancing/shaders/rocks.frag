#version 430

const float M_PI = 3.1415926;

layout(binding = 1) uniform sampler2D albedo;
layout(binding = 2) uniform sampler2D roughnessMetallic;

layout(push_constant) uniform RockPushConstants {
    mat4 projView;
    vec4 lightPos;
    vec4 lightColor;
    vec4 eye;
} pushConstant;

layout(location = 0) in vec2 inUV;
layout(location = 1) in vec3 inWorldPos;
layout(location = 2) in vec3 inNormal;
layout(location = 3) in vec3 inColor;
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

void main() {
  vec3 normal = normalize(inNormal);
  float roughness = clamp(texture(roughnessMetallic, inUV).g, 0.045, 1.0);

  vec3 p = inWorldPos;

  vec3 l = normalize(pushConstant.lightPos.xyz - p);
  vec3 n = normal;
  vec3 w = normalize(pushConstant.eye.xyz - p);
  vec3 h = normalize(w + l);

  float nw = max(0.0, dot(n, w));
  float nl = max(0.0, dot(n, l));
  float nh = max(0.0, dot(n, h));
  float hl = max(0.0, dot(h, l));
  float wh = max(0.0, dot(h, w));

  vec3 baseColor = texture(albedo, inUV).rgb * inColor;
  vec2 rm = vec2(roughness, 0.0);

  vec3 F0 = mix(vec3(0.04), baseColor, rm.g);
  vec3 specFresnel = fresnel(F0, wh);
  vec3 spec = cookTorrance(nl, nw, nh, wh, specFresnel, rm.r) * nl / max (0.001, 4.0 * nl * nw);
  vec3 diff = (vec3(1.0) - specFresnel) * nl / M_PI;
  float gamma = 2.2;

  outColor = pow(vec4((diff * mix(baseColor, vec3(0.0), rm.g) + spec) * pushConstant.lightColor.rgb, 1.0), vec4(1.0 / gamma));
}
