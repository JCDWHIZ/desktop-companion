#version 440
layout(location = 0) in vec2 vUv;
layout(location = 1) flat in int vKind;
layout(location = 2) in float vAlpha;
layout(location = 0) out vec4 fragColor;

const vec3 CYAN = vec3(0.10, 0.86, 0.95);
const vec3 TEAL = vec3(0.10, 0.70, 0.86);

float segment(vec2 p, vec2 a, vec2 b)
{
    vec2 d = b - a;
    return length(p - a - d * clamp(dot(p - a, d) / dot(d, d), 0.0, 1.0));
}
float cover(float d) { return clamp(0.5 - d / max(fwidth(d), 1e-5), 0.0, 1.0); }

float side(vec2 p, vec2 a, vec2 b) { vec2 d = normalize(b - a); return dot(p - a, vec2(d.y, -d.x)); }
// Triangle given anticlockwise.
float wedge(vec2 p, vec2 a, vec2 b, vec2 c) { return max(side(p, a, b), max(side(p, b, c), side(p, c, a))); }
// Dark rim so that symbols read on any wallpaper.
float outlined(float d, inout vec3 color)
{
    color = mix(vec3(0.05, 0.06, 0.10), color, cover(d));
    return cover(d - 0.09);
}

void main()
{
    vec2 p = vUv;
    float r = length(p), a = 0.0;
    vec3 color = TEAL;
    if (vKind == 0) {                               // contact shadow
        a = smoothstep(1.0, 0.15, r) * vAlpha;
        fragColor = vec4(0.01, 0.015, 0.03, 1.0) * a;
        return;
    }
    if (vKind == 1) {                               // halo, mostly additive
        float g = pow(max(1.0 - r, 0.0), 2.4) * vAlpha;
        fragColor = vec4(CYAN * g, g * 0.55);
        return;
    }
    if (vKind == 2) {                               // letter Z
        float d = min(min(segment(p, vec2(-0.62, 0.70), vec2(0.62, 0.70)),
                          segment(p, vec2(0.62, 0.70), vec2(-0.62, -0.70))),
                      segment(p, vec2(-0.62, -0.70), vec2(0.62, -0.70)));
        a = cover(d - 0.19);
    } else if (vKind == 3) {                        // motion arc
        float angle = atan(p.y, p.x);
        vec2 end = vec2(cos(0.52), sin(0.52)) * 0.88;
        float d = abs(angle) < 0.52 ? abs(r - 0.88) : length(vec2(p.x, abs(p.y)) - end);
        a = cover(d - 0.055);
    } else if (vKind == 4) {                        // emphasis dash
        vec2 q = abs(vec2(p.x * 2.7, p.y));
        a = cover(length(max(q - vec2(1.7, 0.0), 0.0)) - 0.85);
    } else if (vKind == 5) {                        // bubble
        a = cover(abs(r - 0.78) - 0.16);
    } else if (vKind == 6) {                        // exclamation mark
        color = vec3(1.0, 0.72, 0.20);
        float bar = length(vec2(p.x, p.y - clamp(p.y, -0.12, 0.70))) - mix(0.13, 0.22, smoothstep(-0.12, 0.7, p.y));
        a = outlined(min(bar, length(p - vec2(0.0, -0.66)) - 0.18), color);
    } else if (vKind == 7) {                        // lightning bolt
        color = vec3(1.0, 0.80, 0.25);
        a = outlined(min(wedge(p, vec2(0.28, 0.90), vec2(-0.48, -0.12), vec2(0.18, -0.04)),
                         wedge(-p, vec2(0.28, 0.90), vec2(-0.48, -0.12), vec2(0.18, -0.04))) - 0.05, color);
    } else if (vKind == 8) {                        // nearly empty battery
        color = vec3(0.96, 0.30, 0.28);
        vec2 q = abs(p * vec2(1.0, 0.62));
        float shell = max(q.x - 0.72, q.y - 0.40);
        float bar = max(abs(p.x + 0.46) - 0.14, q.y - 0.26);
        float cap = max(abs(p.x - 0.82) - 0.08, q.y - 0.16);
        a = outlined(min(min(abs(shell) - 0.055, bar), cap), color);
    } else if (vKind == 9) {                        // dust puff
        float puff = min(length(p - vec2(-0.32, -0.12)) - 0.42, min(length(p - vec2(0.30, -0.16)) - 0.38, length(p - vec2(0.0, 0.18)) - 0.46));
        color = vec3(0.80, 0.82, 0.88);
        a = cover(puff) * 0.85;
    } else {                                        // musical note
        vec2 q = p - vec2(-0.26, -0.58);
        q = vec2(q.x * 0.94 + q.y * 0.34, q.y * 0.94 - q.x * 0.34);
        float note = length(q * vec2(1.0, 1.35)) - 0.32;
        note = min(note, segment(p, vec2(0.0, -0.50), vec2(0.0, 0.72)) - 0.085);
        note = min(note, segment(p, vec2(0.0, 0.72), vec2(0.42, 0.34)) - 0.12);
        a = cover(note);
    }
    a *= vAlpha;
    fragColor = vec4(color * a, a);
}
