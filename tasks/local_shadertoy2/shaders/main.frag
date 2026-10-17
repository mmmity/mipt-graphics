#version 430

layout(location = 0) out vec4 fragColor;
layout(set = 0, binding = 0) uniform sampler2D groundTexture;
layout(set = 0, binding = 1) uniform sampler2D shroomTexture;
layout(set = 0, binding = 2) uniform sampler2D frogTexture;

// Frogert The Frog and Roma the Shroom: Textured Edition
// mipt-graphics-course
// Aleksandr Kanukhin
// some primitives used from https://iquilezles.org/articles/distfunctions/

layout(push_constant) uniform params
{
  float iTime;
} pushConstant;

const int MAX_ITERS = 90;
const float MAX_DIST = 20.0;
const float EPS = 0.000001;

const float M_PI = 3.14159265358979323846264338327950288;

const int typeBody = 0;
const int typeFeatures = 1;
const int typeGround = 2;
const int typeMushLeg = 3;
const int typeMushCap = 4;

const vec2 iResolution = vec2(1280, 720);

float sqr(vec3 v) 
{
    return dot(v,v);
}

float sdRoundCone(vec3 p, vec3 a, vec3 b, float r1, float r2)
{
    vec3  ba = b - a;
    float l2 = sqr(ba);
    float rr = r1 - r2;
    float a2 = l2 - rr * rr;
    float il2 = 1.0 / l2;
    
    vec3 pa = p - a;
    float y = dot(pa, ba);
    float z = y - l2;
    float x2 = sqr(pa * l2 - ba * y);
    float y2 = y * y * l2;
    float z2 = z * z * l2;

    float k = sign(rr) * rr * rr * x2;
    if (sign(z) * a2 * z2 > k) return sqrt(x2 + z2) * il2 - r2;
    if (sign(y) * a2 * y2 < k) return sqrt(x2 + y2) * il2 - r1;
    return (sqrt(x2 * a2 * il2) + y * rr) * il2 - r1;
}

float sdSphere(vec3 p, vec3 o, float r)
{
    return length(p - o) - r;
}

float sdBox(vec3 p, vec3 b, vec3 center)
{
    vec3 q = abs(p - center) - b;
    return length(max(q, 0.0)) + min(max(q.x, max(q.y, q.z)), 0.0);
}

float sdSemisphere(vec3 p, vec3 o, float r, vec3 stp)
{
    float dSphere = sdSphere(p, o, r);
    float dBox = sdBox(p, vec3(2.0 * r, 2.0 * r, 2.0 * r) - r * stp, o + stp * r);
    return max(dSphere, dBox);
}

float sdTorus(vec3 p, vec3 o, vec2 t)
{
    p = p - o;
    vec2 q = vec2(length(p.xz) - t.x, p.y);
    return length(q) - t.y;
}

float sdBarrel(vec3 p, vec3 o, vec3 r1, vec3 r2, vec3 h)
{
    return 0.0;
}

float smoothUnion(float d1, float d2, float k) 
{
    float h = clamp(0.5 + 0.5 * (d2 - d1) / k, 0.0, 1.0 );

    return mix(d2, d1, h) - k * h * (1.0 - h); 
}

float dE(vec3 p, out int type) {
    float dBase = sdRoundCone(p, vec3(0.0, 2.0, 0.0), vec3(1.5, 0.0, 0.0), 1.3, 2.0);

    float dLeftLeg = sdRoundCone(vec3(p.x, p.y, 0.9 * p.z), vec3(1.5, -0.7, -0.8), vec3(-1, -0.7, -0.8), 1.0, 0.6);
    float dRightLeg = sdRoundCone(vec3(p.x, p.y, 0.9 * p.z), vec3(1.5, -0.7, 0.8), vec3(-1, -0.7, 0.8), 1.0, 0.6);
    float dLegs = min(dLeftLeg, dRightLeg); // not using smooth union cs no intersection
    
    float dLeftBicep = sdRoundCone(p, vec3(0.7, 1.4, -0.7), vec3(-1.2, 0.3, -1.4), 0.6, 0.5);
    float dLeftElbow = sdRoundCone(p, vec3(-1.2, 0.3, -1.4), vec3(-1.8, -0.7, -0.8), 0.5, 0.4);
    float dLeftArm = smoothUnion(dLeftBicep, dLeftElbow, 0.1);
    float dRightBicep = sdRoundCone(p, vec3(0.7, 1.4, 0.7), vec3(-1.2, 0.3, 1.4), 0.6, 0.5);
    float dRightElbow = sdRoundCone(p, vec3(-1.2, 0.3, 1.4), vec3(-1.8, -0.7, 0.8), 0.5, 0.4);
    float dRightArm = smoothUnion(dRightBicep, dRightElbow, 0.1);
    
    float dArms = min(dLeftArm, dRightArm);
    
    float dLimbs = min(dLegs, dArms);
    
    float dLeftEyelid = sdSemisphere(p, vec3(-0.5, 3.2, -0.6), 0.4, vec3(1.0, 0.0, 0.0));
    float dRightEyelid = sdSemisphere(p, vec3(-0.5, 3.2, 0.6), 0.4, vec3(1.0, 0.0, 0.0));
    float dEyelids = min(dLeftEyelid, dRightEyelid);
    
    float dBody = smoothUnion(dBase, dLimbs, 0.5);
    dBody = smoothUnion(dBody, dEyelids, 0.2);
    
    float dLeftEye = sdSphere(p, vec3(-0.5, 3.2, -0.6), 0.35);
    float dRightEye = sdSphere(p, vec3(-0.5, 3.2, 0.6), 0.35);
    float dEyes = min(dLeftEye, dRightEye);
    
    float dSmile = sdTorus(p, vec3(-0.5, 2.5, 0), vec2(0.7, 0.1));
    float dFeatures = min(dEyes, dSmile);
    
    float dMushLegTop = sdRoundCone(p, vec3(4, -1.3, 4), vec3(4, 1.5, 4), 1.0, 1.3);
    float dMushLegBottom = sdRoundCone(p, vec3(4, 2.5, 4), vec3(4, 4, 4), 1.3, 1.0);
    float dMushLeg = smoothUnion(dMushLegTop, dMushLegBottom, 0.5);
    
    float dMushCap = sdSemisphere(p, vec3(4, 4.5, 4), 3.0, vec3(0, 1, 0));
    
    float dGround = sdBox(p, vec3(100, 0.1, 100), vec3(0, -1.5, 0));
    // dGround += 0.01 * sin(10.0 * p.x) * sin(7.0 * p.z); // some roughness    
    
    if (dBody < dFeatures && dBody < dGround && dBody < dMushLeg && dBody < dMushCap)
    {
        type = typeBody;
        return dBody;
    }
    if (dFeatures < dBody && dFeatures < dGround && dFeatures < dMushLeg && dFeatures < dMushCap)
    {
        type = typeFeatures;
        return dFeatures;
    }
    if (dMushLeg < dBody && dMushLeg < dFeatures && dMushLeg < dGround && dMushLeg < dMushCap)
    {
        type = typeMushLeg;
        return dMushLeg;
    }
    if (dMushCap < dBody && dMushCap < dFeatures && dMushCap < dGround && dMushCap < dMushLeg)
    {
        type = typeMushCap;
        return dMushCap;
    }
    type = typeGround;
    return dGround;
}

vec3 trace(vec3 from, vec3 dir, out bool hit, out int steps, out int type)
{
    vec3 p = from;
    float totalDist = 0.0;
    hit = false;
    
    for (steps = 0; steps < MAX_ITERS; steps++)
    {
        float dist = dE(p, type);
        
        if (dist < 0.001)
        {
            hit = true;
            break;
        }
        
        totalDist += dist;
        
        if (totalDist > MAX_DIST) break;
            
        p += dist * dir;
    }
    
    return p;
}

// revolve camera around center, using spherical coordinates
// theta from 0 to pi
void getCameraPosition(out vec3 cam, out vec3 dir, in vec2 uv, in vec3 center, float phi, float theta, float r)
{
    cam.x = r * sin(theta) * cos(phi);
    cam.z = r * sin(theta) * sin(phi);
    cam.y = r * cos(theta);
    
    vec3 front = normalize(center - cam);
    vec3 right = normalize(cross(front, vec3(0.0, 1.0, 0.0)));
    vec3 up = normalize(cross(right, front));
    
    dir = normalize(front + uv.x * right + uv.y * up);
}

void revolveBasic(out vec3 cam, out vec3 dir, in vec2 uv)
{
    float phi = pushConstant.iTime / 1.5;
    // float phi = 2.80;
    float theta = M_PI / 2.0 - 0.5;
    float r = 12.0;
    vec3 center = vec3(0.0, 0.0, 0.0);
    getCameraPosition(cam, dir, uv, center, phi, theta, r);
}

vec3 normal(vec3 z, float d)
{
    d /= 2.0;
    int type; // just an architectural flaw

    float dx1 = dE(z + vec3(d, 0, 0), type);
    float dx2 = dE(z - vec3(d, 0, 0), type);
    float dy1 = dE(z + vec3(0, d, 0), type);
    float dy2 = dE(z - vec3(0, d, 0), type);
    float dz1 = dE(z + vec3(0, 0, d), type);
    float dz2 = dE(z - vec3(0, 0, d), type);
    
    return normalize(vec3(dx1 - dx2, dy1 - dy2, dz1 - dz2));
}

vec4 triplanarMapping(vec3 p, vec3 n, sampler2D iChannel)
{
    vec3 w = abs(n);
    w /= max(max(w.x, w.y), w.z);

    vec2 uvx = p.yz * 0.1;
    vec2 uvy = p.xz * 0.1;
    vec2 uvz = p.xy * 0.1;
    vec4 colorx = texture(iChannel, uvx);
    vec4 colory = texture(iChannel, uvy);
    vec4 colorz = texture(iChannel, uvz);
    
    return colorx * w.x + colory * w.y + colorz * w.z;
}

void matchColorType(int colorType, out vec3 diffColor, out vec2 rm, vec3 p)
{
    if (colorType == typeBody)
    {
        vec3 n = normal(p, 0.001);
        vec4 pbr = triplanarMapping(p, n, frogTexture);
        // vec4 pbr = vec4(0);
        diffColor = vec3(0.0, 0.5, 0.0);
        rm = pbr.rg;
    }
    else if (colorType == typeFeatures)
    {
        diffColor = vec3(0.1, 0.1, 0.1);
        rm = vec2(0.2, 0.7);
    }
    else if (colorType == typeGround)
    {
        vec2 uv = (p.xz + vec2(50, 50)) / vec2(100, 100);
        diffColor = texture(groundTexture, uv).rgb;
        rm = vec2(0.6, 0.1);
    }
    else if (colorType == typeMushLeg)
    {
        diffColor = vec3(0.8, 0.7, 0.6);
        rm = vec2(0.4, 0.0);
    }
    else if (colorType == typeMushCap)
    {
        vec3 q = p - vec3(4.0, 4.5, 4.0);
        float u = atan(q.z, q.x) / (M_PI);
        float v = q.y / 3.0;

        vec2 uv = vec2(u, v);

        diffColor = texture(shroomTexture, uv).rgb;
        // diffColor = vec3(1, 0, 0);
        rm = vec2(0.9, 0.3);
    }
}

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

const float gamma = 2.2;
const vec3 lightColor = vec3(1.0);

vec3 getColor(vec3 p, vec3 eye, vec3 lightPos, int colorType)
{
    vec2 rm;
    vec3 baseColor;
    matchColorType(colorType, baseColor, rm, p);

    vec3 l = normalize(lightPos - p);
    vec3 n = normal(p, 0.001);
    vec3 w = normalize(eye - p);
    vec3 h = normalize(w + l);    
    
    // pbr
    float nw = max(0.0, dot(n, w));
    float nl = max(0.0, dot(n, l));
    float nh = max(0.0, dot(n, h));
    float hl = max(0.0, dot(h, l));
    float wh = max(0.0, dot(h, w));
    
    vec3 F0 = mix(vec3(0.04), baseColor, rm.g);
    vec3 specFresnel = fresnel(F0, wh);
    vec3 spec = cookTorrance(nl, nw, nh, wh, specFresnel, rm.r) * nl / max (0.001, 4.0 * nl * nw);
    vec3 diff = (vec3(1.0) - specFresnel) * nl / M_PI;
    
    return pow(vec3((diff * mix(baseColor, vec3(0.0), rm.g) + spec) * lightColor), vec3(1.0 / gamma));
}

vec3 mainImage(vec2 fragCoord)
{
    vec2 uv = fragCoord / iResolution.xy;
    uv.y = 1 - uv.y;  // for some reason it is upside down
    uv = 2.0 * uv - 1.0;
    
    bool hit;
    int steps;

    vec3 eye, dir;

    revolveBasic(eye, dir, uv);
    
    int colorType;
    vec3 p = trace(eye, dir, hit, steps, colorType);    

    if (hit) return getColor(p, eye, vec3(-50, 100, 0), colorType);
    else return vec3(0.0, 0.0, 0.0);
}

void main()
{
  ivec2 uv = ivec2(gl_FragCoord.xy);

  // TODO: Put your shadertoy code here!
  // Simple gradient as a test.
  vec3 color = mainImage(uv);

  fragColor = vec4(color, 1.0);
}