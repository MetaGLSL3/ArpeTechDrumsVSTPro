#version 150

const int groupCount = 8;
const float turn = 6.28318530718;

uniform vec2 resolution;
uniform float travel;
uniform float seconds;
uniform float kick;
uniform float hat;
uniform float level;
uniform float groups[groupCount];
uniform vec3 colours[groupCount];

out vec4 fragment;

float hash(vec2 cell)
{
    return fract(sin(dot(cell, vec2(127.1, 311.7))) * 43758.5453);
}

float particles(float angle, float depth)
{
    vec2 grid = vec2(angle * 48.0, depth * 6.0 + seconds * 2.0);
    vec2 cell = floor(grid);
    vec2 inside = fract(grid) - 0.5;
    float present = step(0.9, hash(cell));
    return present * smoothstep(0.45, 0.0, length(inside));
}

void main()
{
    vec2 point = (gl_FragCoord.xy * 2.0 - resolution) / resolution.y;
    float radius = length(point) / (1.0 + 0.22 * kick);
    float angle = fract(atan(point.y, point.x) / turn + seconds * 0.01);
    float depth = 0.45 / max(radius, 0.02) + travel;

    float sector = angle * float(groupCount);
    int index = int(floor(sector)) % groupCount;
    int following = (index + 1) % groupCount;
    float blend = smoothstep(0.7, 1.0, fract(sector));
    vec3 tint = mix(colours[index], colours[following], blend);
    float energy = mix(groups[index], groups[following], blend);

    float rings = pow(0.5 + 0.5 * cos(depth * turn), 8.0);
    float ribs = pow(0.5 + 0.5 * cos(angle * turn * 24.0), 12.0);
    float fade = smoothstep(0.05, 0.8, radius);

    vec3 colour = tint * (rings * (0.25 + 0.9 * energy + 0.4 * level) + ribs * (0.06 + 0.3 * energy));
    colour *= fade;
    colour += vec3(1.0, 0.7, 0.28) * kick * 0.35 * smoothstep(0.55, 0.0, radius);
    colour += vec3(0.85, 0.95, 1.0) * particles(angle, depth) * hat * fade;

    fragment = vec4(colour, 1.0);
}
