#version 430

layout(location = 0) out vec4 fragColor;

// Shroom cap
// Turns out Roma was a fly agaric all along
const float circleRadius = 2.0;
const float distanceX = 10.0;
const float distanceY = 10.0;

const vec2 sampleResolution = vec2(90, 90);

bool inCircle(vec2 pos)
{
    float left = floor(pos.x / distanceX) * distanceX;
    float right = ceil(pos.x / distanceX) * distanceX;
    float top = ceil(pos.y / distanceY) * distanceY;
    float bottom = floor(pos.y / distanceY) * distanceY;
    bool inTopLeft = distance(vec2(left, top), pos) <= circleRadius;
    bool inBottomLeft = distance(vec2(left, bottom), pos) <= circleRadius;
    bool inTopRight = distance(vec2(right, top), pos) <= circleRadius;
    bool inBottomRight = distance(vec2(right, bottom), pos) <= circleRadius;
    
    return inTopLeft || inBottomLeft || inTopRight || inBottomRight;
}

void main()
{
    vec2 fragCoord = vec2(gl_FragCoord);
    vec2 uv = fragCoord / 1024.0;
    vec2 pos = uv * sampleResolution;
    if (inCircle(pos) && pos.y >= 5.0 && pos.y <= 60.0)
    {
        fragColor = vec4(0.6, 0.6, 0.6, 1.0);
    }
    else
    {
        fragColor = vec4(0.7, 0.2, 0.0, 1.0);
    }
}
