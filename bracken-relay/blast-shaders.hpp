#pragma once

namespace blast {
inline constexpr char vertex[] = R"glsl(#version 330 core
uniform vec4 impact;    // clip-space origin and normalized age
uniform vec4 scale;     // clip-space basis and logical pixels per radius
out vec2 local;

void main() {
    vec2 corner = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    local = mix(vec2(-1.35, -0.35), vec2(1.35, 1.90), corner);
    gl_Position = vec4(impact.xy + local * scale.xy, impact.z + local.y * scale.z, 1.0);
}
)glsl";

inline constexpr char fragment[] = R"glsl(#version 330 core
uniform vec4 impact;
uniform vec4 scale;
uniform vec2 seed;
in vec2 local;
out vec4 result;

float hash(vec2 cell) {
    vec3 v = fract(cell.xyx * vec3(0.1031, 0.1030, 0.0973));
    v += dot(v, v.yzx + 33.33);
    return fract((v.x + v.y) * v.z);
}

float noiseAt(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 w = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1,0)), w.x),
               mix(hash(i + vec2(0,1)), hash(i + vec2(1,1)), w.x), w.y);
}

// Carry the light on the nearest billow along with its signed edge distance.
vec2 billow(vec2 p, vec2 center, vec2 radii) {
    vec2 side = (p - center) / radii;
    float front = sqrt(max(0.0, 1.0 - dot(side, side)));
    float light = dot(vec3(side, front), vec3(-0.65, 0.58, 0.49));
    return vec2(1.0 - length(side), light);
}

vec2 nearer(vec2 a, vec2 b) { return a.x > b.x ? a : b; }

bool ember(vec2 pixel, float age) {
    if (age <= 0.0 || age > 0.68) return false;
    for (int i = 0; i < 8; ++i) {
        float variation = hash(seed + vec2(float(i), 17.0));
        float t = age / (0.32 + 0.36 * variation);
        if (t >= 1.0) continue;
        float side = (i % 2 == 0) ? -1.0 : 1.0;
        vec2 at = vec2(side * (0.08 + t * (0.62 + 0.60 * variation)),
                       0.09 + t * (1.0 - t) * (1.5 + 2.4 * hash(seed + float(i + 1))));
        vec2 d = abs((pixel - at) * scale.w);
        if (d.x + 0.72 * d.y < 0.75 + 1.05 * (1.0 - t)) return true;
    }
    return false;
}

// The pixel grid, ink pattern and noise all travel with the impact.
float inkThreshold(ivec2 cell) {
    const int bayer[16] = int[16](0,8,2,10, 12,4,14,6, 3,11,1,9, 15,7,13,5);
    ivec2 tile = cell & ivec2(3);
    return (float(bayer[4 * tile.y + tile.x]) + 0.5) / 16.0;
}

void main() {
    vec2 cell = floor(local * scale.w);
    vec2 pixel = (cell + 0.5) / scale.w;
    float age = floor(clamp(impact.w, 0.0, 1.0) * 16.0) / 16.0;
    float lift = age * age;
    float size = 0.28 + 0.80 * (1.0 - exp(-5.5 * age));
    float wind = hash(seed) * 0.4 - 0.2;
    vec2 p = (pixel - vec2(wind * lift, 0.53 * lift)) / size;
    if (wind < 0.0) p.x = -p.x;

    vec2 flow = p * 3.8 + seed - vec2(0.32, 1.4) * age;
    float roll = noiseAt(flow);
    float grit = noiseAt(flow * 2.7 + 7.3);
    p.x += 0.34 * (roll - 0.5);
    p.y += 0.21 * (grit - 0.5);
    vec2 plume = billow(p, vec2(-0.06, 0.32), vec2(0.47, 0.43));
    plume = nearer(plume, billow(p, vec2(-0.48 - 0.09 * age, 0.19 + 0.24 * age), vec2(0.36, 0.31)));
    plume = nearer(plume, billow(p, vec2(0.43 + 0.11 * age, 0.24), vec2(0.38, 0.26)));
    plume = nearer(plume, billow(p, vec2(0.16 + 0.09 * age, 0.56 + 0.28 * age), vec2(0.32, 0.41)));
    float cloud = plume.x + 0.56 * (roll - 0.5) + 0.19 * (grit - 0.5);

    float thinning = smoothstep(0.5, 1.0, age);
    float density = cloud - thinning * (0.32 + 0.65 * grit);
    if (density < 0.0) {
        if (!ember(pixel, age)) discard;
        result = vec4(1.0);
        return;
    }

    // Large black folds alternate with hot faces. Dither the intermediate tones.
    float flash = 1.0 - smoothstep(0.0, 0.24, age);
    float hotBase = (1.0 - smoothstep(0.10, 0.65, age)) * max(0.0, 0.38 - p.y);
    float curls = 0.26 + 0.71 * plume.y + (roll - 0.5) * 1.75 + (grit - 0.5) * 0.85;
    float light = mix(curls + hotBase, 1.0, flash) * (1.0 - 0.82 * thinning);
    float shade = floor(clamp(light, 0.0, 1.0) * 5.0 + 0.5) / 5.0;
    if (thinning > 0.0 && noiseAt(flow * 1.5 + 13.0) < thinning * 0.82) discard;
    result = vec4(vec3(step(inkThreshold(ivec2(cell)), shade)), 1.0);
}
)glsl";
}
