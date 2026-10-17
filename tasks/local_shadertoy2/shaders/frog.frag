#version 430

layout(location = 0) out vec4 fragColor;

// frogskin: roughness and metalness

// noise function taken from https://www.shadertoy.com/view/4dS3Wd
float hash(vec2 p) {vec3 p3 = fract(vec3(p.xyx) * 0.13); p3 += dot(p3, p3.yzx + 3.333); return fract((p3.x + p3.y) * p3.z); }
float noise2d(vec2 x) {
    vec2 i = floor(x);
    vec2 f = fract(x);

	float a = hash(i);
    float b = hash(i + vec2(1.0, 0.0));
    float c = hash(i + vec2(0.0, 1.0));
    float d = hash(i + vec2(1.0, 1.0));

    vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(a, b, u.x) + (c - a) * u.y * (1.0 - u.x) + (d - b) * u.x * u.y;
}

void main()
{
    vec2 fragCoord = vec2(gl_FragCoord);
    vec2 uv = fragCoord / 1024.0;
    float n = noise2d(uv * 50.0);
    float spots = smoothstep(0.55, 0.75, n);

    float roughness = clamp(0.25 + (n - 0.5) * 0.3, 0.1, 0.5);
    float metalness = mix(0.1, 0.75, spots);
    fragColor = vec4(roughness, metalness, 0, 0);
}