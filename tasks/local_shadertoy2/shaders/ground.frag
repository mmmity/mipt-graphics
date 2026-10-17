#version 430

layout(location = 0) out vec4 fragColor;

layout(push_constant) uniform params
{
  float iTime;
} pushConstant;

// Grass shader
// Introducing new recurring character: Tema the roach
// mipt-graphics-course
// Aleksandr Kanukhin

// noise function taken from https://www.shadertoy.com/view/4dS3Wd
float hash(float p) { p = fract(p * 0.011); p *= p + 7.5; p *= p + p; return fract(p); }
float noise(vec3 x) {
    const vec3 step = vec3(110, 241, 171);

    vec3 i = floor(x);
    vec3 f = fract(x);
 
    float n = dot(i, step);

    vec3 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash(n + dot(step, vec3(0, 0, 0))), hash(n + dot(step, vec3(1, 0, 0))), u.x),
                   mix(hash(n + dot(step, vec3(0, 1, 0))), hash(n + dot(step, vec3(1, 1, 0))), u.x), u.y),
               mix(mix(hash(n + dot(step, vec3(0, 0, 1))), hash(n + dot(step, vec3(1, 0, 1))), u.x),
                   mix(hash(n + dot(step, vec3(0, 1, 1))), hash(n + dot(step, vec3(1, 1, 1))), u.x), u.y), u.z);
}

const vec2 sampleResolution = vec2(70, 70);
const float timeCoef = 0.8;

bool inEllipse(vec2 pos, vec2 center, float ar, float r)
{
    vec2 normalizedRel = (pos - center) / vec2(ar, 1);
    return length(normalizedRel) <= r;
}

float inThickLine(vec2 pos, vec2 start, vec2 direction)
{
    vec2 rel = pos - start;
    if (length(rel) > length(direction)) return 0.0;
    vec2 normalizedDir = normalize(direction);
    float dist = distance(rel, normalizedDir * dot(normalizedDir, rel));
    if (dot(normalize(rel), normalize(direction)) <= 0.0) return 0.0;
    float aa = fwidth(dist);
    return 1.0 - smoothstep(0.15 - aa, 0.15 + aa, dist);
    //return dot(normalize(rel), normalize(direction)) > 0.0 && dist < 0.15;
}

void getRoachPosition(out vec2 center, out vec2 direction)
{
    vec2 currentCenter = vec2(0, 0);
    float t = mod(1.0 * pushConstant.iTime, 4.0);
    if (t < 1.0)
    {
        center = currentCenter + vec2(-7.0 + 14.0 * t, 7.0);
        direction = vec2(1, 0);
    }
    else if (t < 2.0)
    {
        center = currentCenter + vec2(7.0, 7.0 - 14.0 * (t - 1.0));
        direction = vec2(0, -1);
    }
    else if (t < 3.0)
    {
        center = currentCenter + vec2(7.0 - 14.0 * (t - 2.0), -7.0);
        direction = vec2(-1, 0);
    }
    else
    {
        center = currentCenter + vec2(-7.0, -7.0 + 14.0 * (t - 3.0));
        direction = vec2(0, 1);
    }
}

const int typeBody = 0;
const int typeFeature = 1;

float inRoach(vec2 pos, out int colorType)
{
    vec2 currentCenter;
    vec2 currentDirection;
    getRoachPosition(currentCenter, currentDirection);
    if (inEllipse(pos, currentCenter,
                       2.0 * abs(currentDirection.x) + 0.5 * abs(currentDirection.y),
                       1.0 * abs(currentDirection.x) + 2.0 * abs(currentDirection.y)))
    {
        colorType = typeBody;
        return 1.0;
    }
    // antennas
    float inFeatures = inThickLine(pos, currentCenter + currentDirection * 1.6,
                                  vec2(2, 1) * currentDirection.x + vec2(1, 2) * currentDirection.y);
    inFeatures = max(inFeatures, inThickLine(pos, currentCenter + currentDirection * 1.6,
                                           vec2(2, -1) * currentDirection.x + vec2(-1, 2) * currentDirection.y));
    // legs
    vec2 nxt = vec2(currentDirection.y, -currentDirection.x);
    inFeatures = max(inFeatures, inThickLine(pos, currentCenter, nxt * 1.5));
    inFeatures = max(inFeatures, inThickLine(pos, currentCenter, nxt * -1.5));
    inFeatures = max(inFeatures, inThickLine(pos, currentCenter, 1.5 * nxt + currentDirection));
    inFeatures = max(inFeatures, inThickLine(pos, currentCenter, -1.5 * nxt + currentDirection));
    inFeatures = max(inFeatures, inThickLine(pos, currentCenter, 1.5 * nxt - currentDirection));
    inFeatures = max(inFeatures, inThickLine(pos, currentCenter, -1.5 * nxt - currentDirection));
    if (inFeatures > 0.0)
    {
        colorType = typeFeature;
        return inFeatures;
    }
    return 0.0;
}

vec4 matchColorType(int colorType)
{
    if (colorType == typeBody)
    {
        return vec4(0.3, 0.2, 0.0, 1.0);
    }
    return vec4(0, 0, 0, 1);
}

void main()
{
    vec2 fragCoord = vec2(gl_FragCoord.xy);
    vec2 uv = fragCoord / 1024.0;
    uv = 2.0 * uv - 1.0;
    vec2 coords = uv * sampleResolution;
    int colorType;
    float time = pushConstant.iTime * timeCoef;
    float noiseBefore = noise(vec3(coords * 5.0, time / 2.0));
    float greenLevel = noiseBefore / 4.0 + 0.3; // model of moving grass
    vec4 backgroundColor = vec4(0.05, greenLevel, 0.1, 1.0);
    
    float coverage = inRoach(coords, colorType);
    if (coverage > 0.0)
    {
        vec4 roachColor = matchColorType(colorType);
        fragColor = mix(backgroundColor, roachColor, coverage);
    }
    else
    {
        fragColor = backgroundColor;
    }
}
