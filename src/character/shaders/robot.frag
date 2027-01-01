#version 440
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"

// Painted-toon shading. Panel lines, plates, lights and the face are drawn
// procedurally in each part's own rest space, so they stay razor sharp at any
// size and move with the part. Material numbers match build_mesh.py.
layout(location = 0) in vec3 vLocal;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec3 vToCamera;
layout(location = 3) in vec3 vViewLocal;
layout(location = 4) flat in int vMaterial;
layout(location = 0) out vec4 fragColor;

const vec3 SHELL = vec3(0.290, 0.312, 0.415);
const vec3 LIGHT = vec3(0.592, 0.622, 0.712);
const vec3 DARK  = vec3(0.185, 0.198, 0.275);
const vec3 HAND  = vec3(0.235, 0.250, 0.345);
const vec3 BLACK = vec3(0.085, 0.092, 0.140);
const vec3 INK   = vec3(0.020, 0.022, 0.040);
const vec3 GLASS = vec3(0.034, 0.039, 0.062);
const vec3 CORAL = vec3(0.905, 0.400, 0.330);
const vec3 CREAM = vec3(0.960, 0.905, 0.810);
const vec3 TEAL  = vec3(0.115, 0.400, 0.480);
const vec3 CYAN  = vec3(0.165, 0.965, 0.985);

float cover(float d) { return clamp(0.5 - d / max(fwidth(d), 1e-5), 0.0, 1.0); }
// Line of the given half width that never thins below a readable pixel size.
float line(float d, float halfWidth)
{
    float px = max(fwidth(d), 1e-5);
    float w = max(halfWidth, px * 0.55);
    return clamp((w - abs(d)) / px + 0.5, 0.0, 1.0) * min(1.0, halfWidth / (px * 0.40));
}

float visor(vec2 q) { return pow(pow(abs(q.x) / 0.93, 2.7) + pow(abs(q.y + 0.12) / 0.71, 2.5), 1.0 / 2.6); }

// One morphable stroke draws eyes, brows and mouths: an ellipse whose centre
// line can bow up or down. Returns coverage in x and soft glow in y.
vec2 lens(vec2 p, vec4 a, vec4 b)
{
    p -= a.xy;
    float c = cos(a.w), s = sin(a.w);
    p = vec2(c * p.x + s * p.y, c * p.y - s * p.x);
    float u = p.x / a.z, u2 = min(u * u, 1.0);
    // Slim shapes bow like a brush stroke; full ones like a half moon.
    float bow = mix(1.0 - u2, sqrt(1.0 - u2), smoothstep(0.45, 0.90, b.y / max(abs(b.x), 0.001)));
    float d = abs(p.y - b.x * bow) - b.y * sqrt(1.0 - u2);
    // Compensate for the slope of the centre line so strokes keep their weight.
    d /= sqrt(1.0 + pow(2.0 * b.x * clamp(u, -1.0, 1.0) / a.z, 2.0));
    d = max(d, (abs(u) - 1.0) * a.z);
    if (abs(u) > 1.0) d = length(vec2((abs(u) - 1.0) * a.z, p.y));
    d -= b.z;
    float px = max(fwidth(p.x) + fwidth(p.y), 1e-5) * 0.62;
    return vec2(clamp(0.5 - d / px, 0.0, 1.0), exp(-max(d, 0.0) * 11.0)) * b.w;
}

void main()
{
    vec3 n = normalize(vNormal), v = normalize(vToCamera), p = vLocal;
    vec3 base = SHELL;
    float ink = 0.0, edge = 0.0, glass = 0.0, occlusion = 1.0;
    vec3 emit = vec3(0.0);
    float emission = 0.0;
    float glow = viewport.w;

    if (vMaterial == 1) base = LIGHT;
    else if (vMaterial == 2) base = DARK;
    else if (vMaterial == 3) base = HAND;
    else if (vMaterial == 10) base = BLACK;
    else if (vMaterial == 4) {                          // helmet
        vec3 q = p - vec3(0.0, 0.99, 0.0);
        float front = step(0.0, q.z);
        float f = visor(q.xy);
        float half_ = 0.25 + 0.22 * clamp((q.y - 0.65) / 0.30, 0.0, 1.0);
        float plate = min(half_ - abs(q.x), q.z > 0.0 ? q.y - 0.65 : q.z + 0.55);
        base = mix(base, LIGHT * 1.04, cover(-plate));
        ink = line(plate, 0.013);
        edge = line(plate - 0.030, 0.012) * 0.55;
        float outside = cover(plate);
        // Shell seams: one hoop around the visor and short spokes to it.
        float hoop = (f - 1.24) * 0.75;
        float upper = smoothstep(-0.12, 0.02, q.y) * front;
        ink = max(ink, line(hoop, 0.008) * upper * outside * 0.85);
        edge = max(edge, line(hoop + 0.024, 0.009) * upper * outside * 0.28);
        float spoke = abs(q.x) - (0.66 + 0.30 * (q.y - 0.52));
        float between = step(1.0, f) * step(f, 1.24) * step(0.25, q.y) * front;
        ink = max(ink, line(spoke, 0.008) * between * 0.85);
        edge = max(edge, line(spoke + 0.022, 0.008) * between * 0.25);
        float side = q.z + 0.12;
        ink = max(ink, line(side, 0.008) * outside * step(0.1, q.y) * 0.7);
        // Visor bezel and glass.
        float inside = cover((f - 1.0) * 0.7) * front;
        edge = max(edge, line((f - 1.055) * 0.7, 0.013) * front * (0.28 + 0.40 * smoothstep(0.3, -0.6, q.y)));
        ink = max(ink, line((f - 1.0) * 0.7, 0.018) * front);
        glass = inside;
        occlusion = mix(0.72, 1.0, smoothstep(-1.02, -0.45, q.y));
        if (inside > 0.0) {
            // Refract slightly so the face sits behind the glass when he turns.
            vec2 uv = q.xy - vViewLocal.xy / max(vViewLocal.z, 0.2) * 0.055;
            vec2 sum = vec2(0.0);
            for (int i = 0; i < 5; ++i) {
                vec2 s = lens(uv, face[i * 2], face[i * 2 + 1]);
                sum = vec2(max(sum.x, s.x), sum.y + s.y * (i < 2 ? 0.20 : 0.10));
            }
            vec2 cheek = vec2(abs(uv.x) - 0.66, uv.y + 0.50);
            cheek.x -= cheek.y * 0.45;
            float marks = max(max(line(cheek.x + 0.045, 0.012), line(cheek.x, 0.012)), line(cheek.x - 0.045, 0.012))
                * step(abs(cheek.y), 0.035);
            emit = CYAN * (sum.x + (1.0 - sum.x) * (sum.y * 0.55 + marks * (0.16 + 0.30 * look.z))) * inside
                * mix(0.72, 1.0, glow);
            emission = inside;
        }
    } else if (vMaterial == 5) {                        // chest shell
        base = SHELL * 1.12;
        vec2 q = p.xy - vec2(0.0, 0.27);
        float r = length(q) + (p.z > 0.0 ? 0.0 : 9.0);
        float ring = cover(r - 0.205);
        base = mix(base, vec3(0.045, 0.135, 0.180), ring);
        ink = line(r - 0.205, 0.016);
        float lamp = cover(r - 0.150);
        emit = mix(CYAN * 0.86, vec3(0.45, 1.0, 1.0), smoothstep(0.13, 0.03, r)) * lamp * mix(0.45, 1.0, glow)
            + CYAN * ring * (1.0 - lamp) * smoothstep(0.215, 0.150, r) * 0.45 * glow;
        emission = lamp;
        occlusion = mix(0.55, 1.0, smoothstep(0.80, 0.50, p.y));
        edge = line(p.y - 0.13 - 0.35 * p.x * p.x, 0.008) * step(0.0, p.z) * 0.20;
    } else if (vMaterial == 6) {                        // pelvis
        float plate = abs(p.x) - (0.24 + 0.35 * p.y);
        base = mix(DARK * 1.05, LIGHT, cover(-plate));
        ink = line(plate, 0.013);
        edge = line(plate - 0.028, 0.010) * 0.45;
        float belt = p.y - 0.10;
        ink = max(ink, line(belt, 0.007) * cover(plate) * step(0.0, p.z) * 0.8);
        occlusion = mix(1.0, 0.75, smoothstep(0.08, 0.22, p.y));
    } else if (vMaterial == 7) {                        // shin with knee light
        base = DARK;
        float band = max(abs(p.y + 0.005) - 0.034, abs(p.x) - 0.135);
        float on = p.z > 0.0 ? cover(band) : 0.0;
        emit = CYAN * on * mix(0.5, 1.0, glow);
        emission = on;
        ink = p.z > 0.0 ? line(band - 0.012, 0.010) * (1.0 - on) : 0.0;
    } else if (vMaterial == 8) {                        // ear cup
        base = LIGHT;
        float r = length(p.yz);
        base = mix(base, vec3(0.050, 0.090, 0.130), cover(r - 0.325));
        ink = line(r - 0.325, 0.013);
        edge = line(r - 0.360, 0.012) * 0.5;
        // A crescent, thick towards the face and vanishing at the back.
        float lamp = cover(max(r - 0.305, 0.262 - length(p.yz + vec2(0.0, 0.050))));
        emit = CYAN * lamp * mix(0.45, 1.0, glow);
        emission = lamp;
    } else if (vMaterial == 9) {                        // antenna bulb
        float core = smoothstep(0.35, 1.0, dot(n, normalize(v + vec3(-0.15, 0.25, 0.0))));
        fragColor = vec4(mix(vec3(0.02, 0.50, 0.60), mix(CYAN, vec3(0.62, 1.0, 1.0), smoothstep(0.75, 1.0, core)), core)
                         * mix(0.55, 1.0, glow), 1.0);
        return;
    } else if (vMaterial == 11) {                       // boot
        base = LIGHT * 0.96;
        ink = line(p.y + 0.185, 0.007) * 0.55;
        occlusion = mix(0.62, 1.0, smoothstep(-0.24, -0.02, p.y));
    } else if (vMaterial == 12) {                       // armchair
        base = CORAL;
        float piping = length(vec2(abs(p.x) - 0.80, p.y - 0.50)) - 0.105;
        edge = p.z > 0.2 ? line(piping, 0.012) * 0.5 : 0.0;
        occlusion = mix(0.70, 1.0, smoothstep(0.05, 0.45, p.y));
    } else if (vMaterial == 13) {                       // seat cushion
        base = mix(CORAL, CREAM, 0.28);
    } else if (vMaterial == 14) {                       // book cover, with a small star
        base = vec3(0.960, 0.690, 0.230);
        vec2 q = p.xy - vec2(0.25, 0.04);
        float a = atan(q.x, q.y), star = length(q) * (1.0 + 0.32 * cos(a * 5.0 + 3.14159)) - 0.105;
        base = mix(base, CREAM, cover(star) * step(0.0, p.z));
        ink = line(p.x - 0.045, 0.007) * 0.5;
    } else if (vMaterial == 15) {                       // paper, pillow
        base = CREAM;
    } else if (vMaterial == 16) {                       // laptop
        base = LIGHT * 1.12;
        if (p.z > 0.0 && p.y > 0.05) {
            vec2 q = p.xy - vec2(0.0, 0.34);
            float badge = max(abs(length(q) - 0.070) - 0.018, -1.0);
            float dotted = length(q) - 0.028;
            float on = cover(min(badge, dotted));
            emit = CYAN * on; emission = on;
        }
    } else if (vMaterial == 17) {                       // mattress
        base = mix(CREAM, vec3(0.60, 0.72, 0.86), cover(abs(abs(p.y - 0.115) - 0.045) - 0.016));
    } else if (vMaterial == 18) {                       // blanket: folded edge and wide stripes
        float fold = cover(p.x + 0.02);
        float stripe = cover(abs(fract(p.x / 0.52) - 0.5) * 0.52 - 0.055);
        base = mix(mix(TEAL * 1.15, TEAL * 1.75, stripe), CREAM, fold);
        ink = line(p.x + 0.02, 0.010) * 0.5;
    } else if (vMaterial == 19) {                       // parachute canopy
        float gore = atan(p.z / 1.7, p.x / 2.15) / 3.14159265 * 4.0;
        float odd = step(0.5, fract(gore * 0.5));
        base = mix(CORAL, CREAM, odd);
        float seam = (abs(fract(gore + 0.5) - 0.5)) * 0.785 * length(p.xz / vec2(2.15, 1.7)) * 1.9;
        ink = line(seam, 0.012) * 0.45;
        occlusion = dot(p - vec3(0.0, 3.0, 0.0), n) < 0.0 ? 0.55 : 1.0;
    } else if (vMaterial == 20) {                       // cords
        base = vec3(0.35, 0.36, 0.44);
    } else if (vMaterial == 21) {                       // watch
        base = CORAL;
        vec2 q = p.xy - vec2(0.0, -0.41);
        if (p.z > 0.24) {
            float glassy = max(abs(q.x), abs(q.y)) - 0.110;
            float on = cover(glassy);
            float hands = min(max(abs(q.x) - 0.014, abs(q.y - 0.035) - 0.050), max(abs(q.x - 0.030) - 0.044, abs(q.y) - 0.014));
            emit = mix(CYAN * 0.85, INK, cover(hands)) * on; emission = on;
        }
    }

    // Two soft tones, a cool shadow tint, a top sheen and a rim that keeps the
    // dark limbs readable over dark wallpapers.
    const vec3 sun = normalize(vec3(-0.42, 0.78, 0.55));
    float lit = dot(n, sun);
    float tone = 0.62 * smoothstep(-0.30, 0.30, lit) + 0.38 * smoothstep(0.35, 0.85, lit);
    vec3 color = base * mix(vec3(0.46, 0.48, 0.60), vec3(1.05), tone);
    color += base * 0.20 * smoothstep(0.84, 0.99, lit);
    color *= occlusion;
    float fresnel = 1.0 - max(dot(n, v), 0.0);
    color += vec3(0.42, 0.48, 0.66) * smoothstep(0.55, 0.95, fresnel) * (0.20 + 0.30 * max(n.y, 0.0)) * (0.45 + 0.35 * base.b);
    color = mix(color, color + vec3(0.42, 0.44, 0.54), edge);
    color = mix(color, INK, ink);

    vec3 q = p - vec3(0.0, 0.99, 0.0);
    vec3 pane = GLASS + vec3(0.030, 0.036, 0.055) * smoothstep(0.35, -0.9, dot(q.xy, normalize(vec2(0.35, -1.0)))
        + 0.0) * 0.6;
    color = mix(color, pane, glass * (1.0 - ink));
    color = mix(color, emit, emission * (1.0 - glass)) + emit * max(glass, 1.0 - emission) * (1.0 - ink);
    fragColor = vec4(min(color, vec3(1.0)), 1.0);
}
