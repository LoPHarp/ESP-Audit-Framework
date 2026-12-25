#version 440

// Backdrop shader for ESP Audit — a spectrum-lab reading of the classic
// "digital rain". Keeps the glyph fall, but layers it over an engineering
// grid, a slow horizontal RF sweep and CRT scanlines so the whole window
// reads like the face of a piece of bench equipment rather than generic
// hacker-green.
//
// Uniform layout (std140, binding 0) — UNCHANGED from the original so the
// ShaderEffect in Backdrop.qml stays a drop-in:
//   mat4  qt_Matrix
//   float qt_Opacity
//   float time        // seconds-ish, fed by FrameAnimation
//   vec2  size         // pixel size of the effect item
// Output is premultiplied alpha (col already carries its own intensity).

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float time;
    vec2 size;
};

float hash(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

// A cheap "bit cell": either a hollow ring (0) or a flagged bar (1).
float glyph(vec2 f, float bit)
{
    if (bit < 0.5) {
        float e = length((f - vec2(0.5)) / vec2(0.26, 0.34));
        return 1.0 - smoothstep(0.0, 0.32, abs(e - 1.0));
    }
    float bar = (1.0 - smoothstep(0.06, 0.11, abs(f.x - 0.5))) * step(0.16, f.y) * step(f.y, 0.84);
    vec2 d = f - vec2(0.5, 0.18);
    float flag = 1.0 - smoothstep(0.04, 0.09, abs(d.x + d.y * 0.8));
    flag *= step(-0.3, d.x) * step(d.x, 0.0) * step(0.0, d.y) * step(d.y, 0.3);
    return max(bar, flag);
}

void main()
{
    vec2 uv = qt_TexCoord0;
    vec2 p = uv * size;

    vec3 green  = vec3(0.30, 1.00, 0.52);
    vec3 cyan   = vec3(0.18, 0.89, 0.90);
    vec3 purple = vec3(0.62, 0.36, 1.00);

    // ---------- 1. glyph rain ----------
    vec2 cell = vec2(16.0, 22.0);
    vec2 id = floor(p / cell);
    vec2 f = fract(p / cell);

    float colHash = hash(vec2(id.x, 3.1));
    float colOn = step(0.42, hash(vec2(id.x, 9.7)));
    float speed = mix(2.5, 7.0, colHash);
    float len = mix(8.0, 28.0, hash(vec2(id.x, 7.7)));
    float rows = size.y / cell.y;
    float pos = mod(time * speed + colHash * 1000.0, rows + len);
    float d = pos - id.y;
    float inTrail = step(0.0, d) * step(d, len) * colOn;

    float fade = pow(1.0 - clamp(d / len, 0.0, 1.0), 2.0);
    float head = 1.0 - smoothstep(0.0, 1.2, d);

    float rate = 0.25 + 0.9 * hash(id + 5.3);
    float tick = floor(time * rate + hash(id) * 20.0);
    float bit = step(0.5, hash(id + tick * 0.37));
    float g = glyph(f, bit);

    vec3 rainCol = mix(purple, green, fade);
    rainCol = mix(rainCol, vec3(0.85, 1.0, 0.95), head);   // bright cyan-white head
    float rainA = g * inTrail * (0.13 + 0.80 * fade);

    vec3 col = rainCol * rainA;

    // ---------- 2. engineering grid ----------
    // fine minor grid + brighter major grid, barely-there cyan.
    vec2 gMinor = abs(fract(p / 34.0) - 0.5);
    float minor = 1.0 - smoothstep(0.0, 0.028, min(gMinor.x, gMinor.y));
    vec2 gMajor = abs(fract(p / 136.0) - 0.5);
    float major = 1.0 - smoothstep(0.0, 0.010, min(gMajor.x, gMajor.y));
    col += cyan * minor * 0.020;
    col += cyan * major * 0.050;

    // ---------- 3. slow horizontal RF sweep ----------
    // a soft vertical bright band creeping left->right, like an analyser cursor.
    float sweep = fract(uv.x * 0.5 - time * 0.028);
    float band = exp(-pow((sweep - 0.5) / 0.045, 2.0));
    col += cyan * band * 0.055;

    // ---------- 4. CRT scanlines ----------
    float scan = 0.5 + 0.5 * sin(p.y * 2.0);
    col *= mix(1.0, 0.80, scan * 0.6);

    float a = clamp(max(max(col.r, col.g), col.b), 0.0, 1.0);
    fragColor = vec4(col, a) * qt_Opacity;
}
