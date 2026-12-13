#include "render/Shaders.h"

namespace shaders {

const char* kFullscreenVS = R"GLSL(#version 330 core
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)GLSL";

// ---------------------------------------------------------------------------
// Backdrop for the Steiner views: dark gradient, vignette, and (2D) a faint
// grid like a glass plate.
const char* kBackgroundFS = R"GLSL(#version 330 core
uniform vec2 uView;
uniform int uMode;
out vec4 o;
void main() {
    vec2 uv = gl_FragCoord.xy / uView;
    vec3 col = mix(vec3(0.014, 0.018, 0.030), vec3(0.055, 0.068, 0.098), uv.y);
    float v = length((uv - 0.5) * vec2(uView.x / uView.y, 1.0));
    col *= 1.0 - 0.45 * smoothstep(0.4, 1.25, v);
    if (uMode == 0) {
        vec2 g = abs(fract(gl_FragCoord.xy / 40.0) - 0.5);
        float line = 1.0 - smoothstep(0.0, 0.03, 0.5 - max(g.x, g.y));
        col += vec3(0.025, 0.038, 0.055) * line;
    }
    o = vec4(col, 1.0);
}
)GLSL";

// ---------------------------------------------------------------------------
// Instanced capsules in pixel coordinates (y down). A dot is a capsule whose
// two ends coincide. Styles: 0 solid, 1 dashed, 2 pin (terminal), 3 iridescent
// soap-film edge.
const char* kShapeVS = R"GLSL(#version 330 core
layout(location = 0) in vec2 aCorner;
layout(location = 1) in vec4 iSeg;
layout(location = 2) in vec4 iParam;
layout(location = 3) in vec4 iColor;
uniform vec2 uView;
out vec2 vP;
flat out vec4 vSeg;
flat out vec4 vParam;
flat out vec4 vColor;
void main() {
    vec2 a = iSeg.xy, b = iSeg.zw, d = b - a;
    float L = length(d);
    vec2 dir = L > 1e-4 ? d / L : vec2(1.0, 0.0);
    vec2 nrm = vec2(-dir.y, dir.x);
    float ext = iParam.x + iParam.y * 4.0 + 1.5;
    vec2 p = (a + b) * 0.5 + dir * aCorner.x * (L * 0.5 + ext) + nrm * aCorner.y * ext;
    if (iParam.z > 3.5) p = mix(min(a, b) - 2.0, max(a, b) + 2.0, aCorner * 0.5 + 0.5);   // rounded rectangle
    vP = p;
    vSeg = iSeg;
    vParam = iParam;
    vColor = iColor;
    gl_Position = vec4(p.x / uView.x * 2.0 - 1.0, 1.0 - p.y / uView.y * 2.0, 0.0, 1.0);
}
)GLSL";

const char* kShapeFS = R"GLSL(#version 330 core
in vec2 vP;
flat in vec4 vSeg;
flat in vec4 vParam;
flat in vec4 vColor;
uniform float uTime;
out vec4 o;
void main() {
    vec2 a = vSeg.xy, b = vSeg.zw, pa = vP - a, ba = b - a;
    float L2 = dot(ba, ba);
    float h = L2 > 1e-8 ? clamp(dot(pa, ba) / L2, 0.0, 1.0) : 0.0;
    float centre = length(pa - ba * h);
    float r = vParam.x;
    float d = centre - r;
    float style = vParam.z;
    if (style > 3.5) {                           // rounded rectangle a..b, corner radius r
        vec2 q = abs(vP - (a + b) * 0.5) - abs(b - a) * 0.5 + r;
        d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
    }
    float cov = clamp(0.5 - d, 0.0, 1.0);
    vec3 col = vColor.rgb;
    if (style > 0.5 && style < 1.5) {            // dashed
        float s = h * sqrt(L2);
        cov *= step(fract(s / 9.0), 0.55);
    } else if (style > 1.5 && style < 2.5) {     // pin head with a highlight
        vec2 q = (vP - a) / max(r, 1e-3);
        float rr = length(q);
        float hl = clamp(1.0 - length(q - vec2(-0.35, -0.38)) * 1.15, 0.0, 1.0);
        col = col * (0.50 + 0.35 * (1.0 - rr)) + vec3(1.0) * pow(hl, 2.0) * 0.9;
        col = mix(col, col * 0.35, smoothstep(0.70, 0.95, rr));
    } else if (style > 2.5 && style < 3.5) {     // soap-film edge: drifting interference colours
        float x = h * sqrt(L2) * 0.0045 + vParam.w + uTime * 0.04;
        vec3 film = 0.5 + 0.5 * cos(6.28318 * (x + vec3(0.0, 0.33, 0.67)));
        float core = clamp(1.0 - centre / max(r, 0.5), 0.0, 1.0);
        col = mix(film, vec3(1.0), 0.35 + 0.5 * core * core) * col;
    }
    float glow = vParam.y > 0.0 ? exp(-max(d, 0.0) / vParam.y) * 0.5 * (1.0 - cov) : 0.0;
    float alpha = cov * vColor.a;
    o = vec4(col * (alpha + glow * vColor.a), alpha);
}
)GLSL";

// ---------------------------------------------------------------------------
// Instanced spheres (iB.w = 0: iA = centre, radius) and cylinders
// (iB.w = 1: iA = start, radius; iB.xyz = end). iColor.a is emission.
const char* kMeshVS = R"GLSL(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
layout(location = 2) in vec4 iA;
layout(location = 3) in vec4 iB;
layout(location = 4) in vec4 iColor;
uniform mat4 uVP;
out vec3 vW;
out vec3 vN;
flat out vec4 vC;
void main() {
    vec3 wp, wn;
    if (iB.w < 0.5) {
        wp = iA.xyz + aPos * iA.w;
        wn = aNrm;
    } else {
        vec3 a = iA.xyz, ax = iB.xyz - a;
        float L = length(ax);
        vec3 z = L > 1e-6 ? ax / L : vec3(0.0, 1.0, 0.0);
        vec3 t = abs(z.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
        vec3 x = normalize(cross(t, z));
        vec3 y = cross(z, x);
        wp = a + (x * aPos.x + y * aPos.y) * iA.w + z * aPos.z * L;
        wn = x * aNrm.x + y * aNrm.y;
    }
    vW = wp;
    vN = wn;
    vC = iColor;
    gl_Position = uVP * vec4(wp, 1.0);
}
)GLSL";

const char* kMeshFS = R"GLSL(#version 330 core
in vec3 vW;
in vec3 vN;
flat in vec4 vC;
uniform vec3 uEye;
out vec4 o;
void main() {
    vec3 n = normalize(vN), v = normalize(uEye - vW);
    vec3 L1 = normalize(vec3(0.5, 0.8, 0.45)), L2 = normalize(vec3(-0.6, 0.25, -0.6));
    float d1 = max(dot(n, L1), 0.0), d2 = max(dot(n, L2), 0.0);
    float sp = pow(max(dot(n, normalize(L1 + v)), 0.0), 64.0);
    float rim = pow(1.0 - max(dot(n, v), 0.0), 3.0);
    float hemi = 0.5 + 0.5 * n.y;
    vec3 base = vC.rgb;
    vec3 col = base * (0.10 + 0.12 * hemi + 0.70 * d1 + 0.22 * d2) + vec3(0.55) * sp + base * rim * 0.5 + base * vC.a;
    float dist = length(uEye - vW);
    col = mix(col, vec3(0.025, 0.032, 0.05), clamp((dist - 2.5) / 8.0, 0.0, 0.6));
    o = vec4(col, 1.0);
}
)GLSL";

// ---------------------------------------------------------------------------
// Shared by both bubble shaders (each is "#version" + kFilmCommonFS + its body).
//
// Thin-film colour: Airy reflectance of a water film (n = 1.33) in air for s
// and p polarisation at 24 wavelengths, converted to RGB with the CIE 1931
// matching functions (uWl holds the per-wavelength RGB weights, normalised so
// that a flat spectrum is white).
//
// hash13() is adapted from "Hash without Sine" by David Hoskins
// (https://www.shadertoy.com/view/4djSRW), under the MIT License:
//
//   Copyright (c) 2014 David Hoskins.
//
//   Permission is hereby granted, free of charge, to any person obtaining a copy
//   of this software and associated documentation files (the "Software"), to deal
//   in the Software without restriction, including without limitation the rights
//   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
//   copies of the Software, and to permit persons to whom the Software is
//   furnished to do so, subject to the following conditions:
//
//   The above copyright notice and this permission notice shall be included in
//   all copies or substantial portions of the Software.
//
//   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
//   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
//   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
//   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
//   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
//   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
//   SOFTWARE.
const char* kFilmCommonFS = R"GLSL(
#define NW 24
const float PI = 3.14159265;
uniform vec3 uWl[24];

float hash13(vec3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.zyx + 31.32);
    return fract((p.x + p.y) * p.z);
}
float vnoise(vec3 p) {
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash13(i), hash13(i + vec3(1, 0, 0)), f.x),
                   mix(hash13(i + vec3(0, 1, 0)), hash13(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(hash13(i + vec3(0, 0, 1)), hash13(i + vec3(1, 0, 1)), f.x),
                   mix(hash13(i + vec3(0, 1, 1)), hash13(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
float fbm(vec3 p) {
    float a = 0.5, s = 0.0;
    for (int i = 0; i < 4; i++) {
        s += a * vnoise(p);
        p = p * 2.03 + vec3(1.7, 9.2, 3.1);
        a *= 0.5;
    }
    return s / 0.9375;
}

vec3 filmReflect(float dnm, float cosi) {
    const float n = 1.33;
    float sin2t = (1.0 - cosi * cosi) / (n * n);
    float cost = sqrt(max(1.0 - sin2t, 0.0));
    float rs = (cosi - n * cost) / (cosi + n * cost);
    float rp = (n * cosi - cost) / (n * cosi + cost);
    float rs2 = rs * rs, rp2 = rp * rp;
    float k = 4.0 * PI * n * dnm * cost;
    vec3 acc = vec3(0.0);
    for (int i = 0; i < NW; i++) {
        float lam = 390.0 + float(i) * (310.0 / float(NW - 1));
        float c = cos(k / lam);
        float Rs = 2.0 * rs2 * (1.0 - c) / (1.0 + rs2 * rs2 - 2.0 * rs2 * c);
        float Rp = 2.0 * rp2 * (1.0 - c) / (1.0 + rp2 * rp2 - 2.0 * rp2 * c);
        acc += uWl[i] * (0.5 * (Rs + Rp));
    }
    acc = max(acc, 0.0);
    // The CIE-to-sRGB conversion slightly overshoots the gamut; pull it back a touch.
    acc = mix(vec3(dot(acc, vec3(0.2126, 0.7152, 0.0722))), acc, 0.85);
    return clamp(acc, 0.0, 1.0);
}

vec3 aces(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
)GLSL";

// ---------------------------------------------------------------------------
// Bubble clusters, ray traced analytically.
//
// Every film is a sphere (or plane) in the family f_i = f_j or f_i = 0 with
// f_i(x) = (|x - c_i|^2 - r_i^2) / r_i, so along a ray every f_i is a quadratic
// in t. The ray starts in the cell with the smallest f (or the air, f = 0) and
// the next film is the first root of f_cell - f_k for any other cell k: O(N)
// work per film crossed. Films are too thin to bend light, so the ray goes
// straight on; at each film we add the reflected environment weighted by the
// thin-film reflectance (kFilmCommonFS) and pass on the rest. Thickness:
// gravity drains the film, so it thins from bottom to top; it is stirred by
// drifting, domain-warped noise. Plateau borders (the liquid channels where
// three films meet) are drawn near each triple junction. See
// docs/ALGORITHMS.md for the full description.
const char* kBubbleFS = R"GLSL(
out vec4 fragColor;
uniform vec2 uView;
uniform vec3 uCamPos, uCamRight, uCamUp, uCamFwd;
uniform float uTanHalfFov;
uniform int uN;
uniform vec4 uB[16];      // centre, radius
uniform vec4 uInfo[16];   // pattern seed, thickness multiplier, age (s), unused
uniform float uTime, uSwirlT, uThick, uDrain, uExposure, uBorder;
uniform int uEnv, uSpp;
uniform vec3 uSun;

// --- Environments ----------------------------------------------------------

float softbox(vec3 d, vec3 axis, vec2 hs, float soft) {
    float c = dot(d, axis);
    if (c <= 0.0) return 0.0;
    vec3 u = normalize(cross(abs(axis.y) < 0.99 ? vec3(0, 1, 0) : vec3(1, 0, 0), axis));
    vec3 v = cross(axis, u);
    vec2 q = vec2(dot(d, u), dot(d, v)) / c;
    vec2 e = 1.0 - smoothstep(hs - soft, hs + soft, abs(q));
    float fall = clamp(1.0 - 0.3 * dot(q / hs, q / hs), 0.0, 1.0);
    return e.x * e.y * (0.75 + 0.25 * fall);
}

vec3 envStudio(vec3 d) {
    vec3 col = mix(vec3(0.010, 0.011, 0.014), vec3(0.040, 0.044, 0.055), smoothstep(-0.3, 1.0, d.y));
    col += vec3(1.00, 0.97, 0.92) * 7.0 * softbox(d, normalize(vec3(-0.75, 0.45, 0.55)), vec2(0.42, 0.30), 0.02);
    col += vec3(0.85, 0.92, 1.00) * 5.0 * softbox(d, normalize(vec3(0.85, 0.15, 0.40)), vec2(0.10, 0.55), 0.015);
    col += vec3(1.0) * 1.4 * softbox(d, normalize(vec3(0.15, 0.95, -0.30)), vec2(0.55, 0.55), 0.1);
    col += vec3(1.00, 0.88, 0.75) * 2.5 * softbox(d, normalize(vec3(-0.25, 0.05, -0.95)), vec2(0.30, 0.16), 0.02);
    col += vec3(0.05, 0.045, 0.04) * (1.0 - smoothstep(-0.7, -0.05, d.y));
    // A broad, soft overhead diffuser (as in bubble photography), so the
    // swirling interference colours show across the films, not only in the
    // reflections of the small softboxes.
    col += vec3(0.95, 0.97, 1.00) * 1.1 * smoothstep(-0.15, 0.85, d.y);
    return col;
}

vec3 bgStudio(vec3 d) {
    vec3 col = mix(vec3(0.006, 0.007, 0.009), vec3(0.030, 0.034, 0.044), smoothstep(-0.6, 0.9, d.y));
    col += vec3(0.04, 0.04, 0.045) * pow(max(dot(d, normalize(vec3(-0.75, 0.45, 0.55))), 0.0), 3.0);
    return col;
}

vec3 envOutdoor(vec3 d) {
    bool sunset = uEnv == 2;
    vec3 zen = sunset ? vec3(0.10, 0.13, 0.30) : vec3(0.16, 0.34, 0.75);
    vec3 hor = sunset ? vec3(1.00, 0.52, 0.28) : vec3(0.70, 0.82, 0.96);
    float y = d.y;
    vec3 col;
    if (y > 0.0) {
        col = mix(hor, zen, pow(clamp(y, 0.0, 1.0), 0.45));
        vec2 uv = d.xz / (y + 0.12);
        float cl = smoothstep(0.52, 0.85, fbm(vec3(uv * 0.55, uTime * 0.01)));
        vec3 cloud = sunset ? vec3(1.0, 0.62, 0.42) * 1.2 : vec3(1.05);
        col = mix(col, cloud, cl * 0.8 * smoothstep(0.0, 0.15, y));
    } else {
        vec2 uv = d.xz / (-y + 0.05);
        float gn = fbm(vec3(uv * 1.5, 3.1));
        vec3 grass = sunset ? mix(vec3(0.06, 0.05, 0.03), vec3(0.14, 0.11, 0.05), gn)
                            : mix(vec3(0.07, 0.15, 0.04), vec3(0.20, 0.30, 0.09), gn);
        col = grass * (0.55 + 0.45 * (1.0 - smoothstep(-0.4, 0.0, y)));
    }
    vec3 hd = normalize(vec3(d.x, 0.0, d.z) + vec3(1e-5));
    float th = 0.035 + 0.06 * fbm(hd * 3.0 + 7.0) + 0.025 * fbm(hd * 14.0 + 2.0);
    float tree = (1.0 - smoothstep(th - 0.008, th, y)) * step(-0.02, y);
    vec3 treeCol = (sunset ? vec3(0.03, 0.02, 0.02) : vec3(0.03, 0.07, 0.03)) *
                   (0.6 + 0.8 * fbm(hd * 60.0 + vec3(0.0, y * 60.0, 0.0)));
    col = mix(col, treeCol, tree);
    col = mix(col, hor * 0.9, exp(-abs(y) * 30.0) * 0.35);
    float sd = max(dot(d, uSun), 0.0);
    vec3 sunCol = sunset ? vec3(1.0, 0.6, 0.3) : vec3(1.0, 0.95, 0.85);
    col += sunCol * (pow(sd, 1500.0) * 120.0 + pow(sd, 80.0) * 0.8 + pow(sd, 6.0) * 0.18);
    return col;
}

vec3 env(vec3 d) { return uEnv == 0 ? envStudio(d) : envOutdoor(d); }

vec3 background(vec3 d) {
    if (uEnv == 0) return bgStudio(d);
    return envOutdoor(d) * 0.85;   // a touch darker than the reflections, like a photo exposed for the bubbles
}

// --- Thin film -------------------------------------------------------------

float filmThickness(vec3 p, int own) {
    vec4 B = uB[own], I = uInfo[own];
    vec3 q = (p - B.xyz) / B.w;
    float ang = I.x * 6.2831 + uSwirlT * 0.15;
    float cs = cos(ang), sn = sin(ang);
    vec3 qr = vec3(cs * q.x - sn * q.z, q.y, sn * q.x + cs * q.z);
    vec2 w = vec2(fbm(qr * 1.6 + vec3(I.x * 17.0, uSwirlT * 0.20, 0.0)),
                  fbm(qr * 1.6 + vec3(5.2, -uSwirlT * 0.17, I.x * 9.0)));
    float nz = fbm(qr * 2.2 + vec3(w * 2.5, uSwirlT * 0.1) + vec3(0.0, -uSwirlT * 0.25, 0.0));
    float hh = clamp(q.y + 0.55 * (nz - 0.5), -1.0, 1.0);
    float f = hh * 0.5 + 0.5;                       // 0 at the bottom, 1 at the top
    float top = max(0.03, 1.0 - uDrain);
    float base = uThick * I.y * (1.0 + 0.9 * exp(-I.z / 5.0));   // freshly blown films are thicker
    return base * mix(1.7, top, pow(f, 0.9)) * (0.8 + 0.4 * nz);
}

float fAt(int i, vec3 p) {
    vec3 d = p - uB[i].xyz;
    return (dot(d, d) - uB[i].w * uB[i].w) / uB[i].w;
}

void shadeFilm(vec3 p, vec3 rd, int a, int b, inout vec3 col, inout vec3 thr) {
    vec3 ga = a >= 0 ? 2.0 * (p - uB[a].xyz) / uB[a].w : vec3(0.0);
    vec3 gb = b >= 0 ? 2.0 * (p - uB[b].xyz) / uB[b].w : vec3(0.0);
    vec3 n = normalize(ga - gb + vec3(1e-9));
    if (dot(n, rd) > 0.0) n = -n;
    float cosi = clamp(-dot(rd, n), 1e-3, 1.0);
    int own = a < 0 ? b : (b < 0 ? a : min(a, b));
    vec3 R = filmReflect(filmThickness(p, own), cosi);

    if (uBorder > 0.0) {
        // Distance to the nearest triple junction (where a third cell's f equals ours).
        float fa = a >= 0 ? fAt(a, p) : 0.0;
        float dmin = 1e9;
        vec3 gdir = vec3(0.0, 1.0, 0.0);
        if (a >= 0 && b >= 0) {
            float dd = -fa / max(length(ga), 1e-6);
            if (dd < dmin) { dmin = dd; gdir = -ga; }
        }
        for (int m = 0; m < 16; m++) {
            if (m >= uN) break;
            if (m == a || m == b) continue;
            vec3 g = 2.0 * (p - uB[m].xyz) / uB[m].w - ga;
            float dd = (fAt(m, p) - fa) / max(length(g), 1e-6);
            if (dd < dmin) { dmin = dd; gdir = g; }
        }
        float bd = max(dmin, 0.0) / (uBorder * uB[own].w);
        float border = exp(-bd * bd);
        if (border > 1e-3) {
            float F = 0.02 + 0.98 * pow(1.0 - cosi, 5.0);
            R = mix(R, vec3(2.0 * F / (1.0 + F)), border);
            vec3 tn = normalize(n + normalize(gdir + vec3(1e-9)) * border * 0.9);
            col += thr * border * 0.3 * env(reflect(rd, tn));
            thr *= 1.0 - 0.45 * border;
        }
    }
    col += thr * R * env(reflect(rd, n));
    thr *= vec3(1.0) - R;
}

float firstRoot(float a, float b, float c, float t0) {
    if (abs(a) < 1e-9) {
        if (abs(b) < 1e-12) return 1e9;
        float t = -c / b;
        return t > t0 ? t : 1e9;
    }
    float disc = b * b - 4.0 * a * c;
    if (disc < 0.0) return 1e9;
    float s = sqrt(disc);
    float q = -0.5 * (b + (b >= 0.0 ? s : -s));
    float r1 = q / a;
    float r2 = abs(q) > 1e-20 ? c / q : r1;
    float lo = min(r1, r2), hi = max(r1, r2);
    if (lo > t0) return lo;
    if (hi > t0) return hi;
    return 1e9;
}

vec3 trace(vec3 ro, vec3 rd) {
    float qa[16], qb[16], qc[16];
    for (int i = 0; i < 16; i++) {
        if (i >= uN) break;
        vec3 o = ro - uB[i].xyz;
        float ir = 1.0 / uB[i].w;
        qa[i] = ir;
        qb[i] = 2.0 * dot(o, rd) * ir;
        qc[i] = (dot(o, o) - uB[i].w * uB[i].w) * ir;
    }
    const float EPS = 2e-4;
    float t = 0.0;
    int cell = -1;
    float m0 = 0.0;
    for (int i = 0; i < 16; i++) {
        if (i >= uN) break;
        if (qc[i] < m0) { m0 = qc[i]; cell = i; }
    }
    vec3 col = vec3(0.0), thr = vec3(1.0);
    for (int layer = 0; layer < 18; layer++) {
        float ca = 0.0, cb = 0.0, cc = 0.0;
        if (cell >= 0) { ca = qa[cell]; cb = qb[cell]; cc = qc[cell]; }
        float best = 1e9;
        int nxt = -2;
        if (cell >= 0) {
            float r = firstRoot(ca, cb, cc, t + EPS);
            if (r < best) { best = r; nxt = -1; }
        }
        for (int k = 0; k < 16; k++) {
            if (k >= uN) break;
            if (k == cell) continue;
            float r = firstRoot(ca - qa[k], cb - qb[k], cc - qc[k], t + EPS);
            if (r < best) { best = r; nxt = k; }
        }
        if (nxt == -2) break;
        t = best;
        shadeFilm(ro + rd * t, rd, cell, nxt, col, thr);
        float tt = t + EPS, m = 0.0;
        cell = -1;
        for (int i = 0; i < 16; i++) {
            if (i >= uN) break;
            float f = (qa[i] * tt + qb[i]) * tt + qc[i];
            if (f < m) { m = f; cell = i; }
        }
        if (max(thr.r, max(thr.g, thr.b)) < 0.01) break;
    }
    return col + thr * background(rd);
}

void main() {
    vec2 offs[4] = vec2[4](vec2(0.375, 0.125), vec2(0.875, 0.375), vec2(0.125, 0.625), vec2(0.625, 0.875));
    vec3 acc = vec3(0.0);
    float aspect = uView.x / uView.y;
    for (int s = 0; s < 4; s++) {
        if (s >= uSpp) break;
        vec2 off = uSpp == 1 ? vec2(0.5) : (uSpp == 2 ? offs[s * 3] : offs[s]);
        vec2 ndc = (floor(gl_FragCoord.xy) + off) / uView * 2.0 - 1.0;
        vec3 rd = normalize(uCamFwd + uCamRight * ndc.x * uTanHalfFov * aspect + uCamUp * ndc.y * uTanHalfFov);
        acc += trace(uCamPos, rd);
    }
    vec3 col = aces(acc / float(uSpp) * uExposure);
    vec2 uv = gl_FragCoord.xy / uView;
    col *= 1.0 - 0.22 * smoothstep(0.5, 1.15, length((uv - 0.5) * vec2(aspect, 1.0)));
    col = pow(col, vec3(1.0 / 2.2));
    col += (hash13(vec3(gl_FragCoord.xy, uTime * 60.0)) - 0.5) / 255.0;
    fragColor = vec4(col, 1.0);
}
)GLSL";

// ---------------------------------------------------------------------------
// Flat bubble clusters (a bubble raft seen from above).
//
// Each pixel is a point p in the plane. The cell is the smallest of the f_i
// (or the open water, f = 0); the distance to a wall between cells a and b is
// about (f_b - f_a) / |grad f_b - grad f_a|, which gives anti-aliased film
// lines of constant width. The liquid at a junction (the Plateau border)
// fills the region where the product of the distances to the two nearest
// walls is small: its sides are concave, like the curved triangles seen in
// real two-dimensional foams. Inside a cell we see the bubble's cap, a
// dome of radius r, with thin-film colour from the dome's slope and a
// thickness that drains from the top of the dome to its foot.
const char* kBubble2DFS = R"GLSL(
out vec4 fragColor;
uniform vec2 uView;       // render size in pixels
uniform vec3 uMap;        // pixels per unit, origin x, origin y (pixels, y down)
uniform float uPx;        // render pixels per window pixel
uniform int uN;
uniform vec4 uB[32];      // centre (x, y), unused, radius
uniform vec4 uInfo[32];   // pattern seed, thickness multiplier, age (s), unused
uniform float uTime, uSwirlT, uThick, uDrain, uExposure, uBorder;
uniform int uEnv, uHover;

vec3 sky(vec3 r) {
    vec3 L1 = normalize(vec3(-0.45, 0.55, 0.70)), L2 = normalize(vec3(0.65, -0.35, 0.68));
    vec3 lc = uEnv == 2 ? vec3(1.0, 0.70, 0.45) : (uEnv == 1 ? vec3(1.0, 0.97, 0.90) : vec3(1.0, 0.97, 0.92));
    vec3 amb = uEnv == 2 ? mix(vec3(0.20, 0.10, 0.12), vec3(0.45, 0.30, 0.40), r.z)
             : (uEnv == 1 ? mix(vec3(0.30, 0.42, 0.55), vec3(0.45, 0.62, 0.90), r.z)
                          : mix(vec3(0.02, 0.022, 0.028), vec3(0.20, 0.21, 0.24), r.z));
    // A broad soft panel overhead, so the interference colours show across the caps.
    amb += (uEnv == 2 ? vec3(1.0, 0.75, 0.6) : vec3(0.95, 0.97, 1.0)) * 1.6 * smoothstep(0.35, 0.95, r.z);
    float s1 = smoothstep(0.975, 0.990, dot(r, L1)), s2 = smoothstep(0.988, 0.996, dot(r, L2));
    return amb + lc * (6.0 * s1) + vec3(0.85, 0.92, 1.0) * (2.5 * s2);
}

vec3 water(vec2 w) {
    vec3 deep = uEnv == 2 ? vec3(0.030, 0.018, 0.020) : (uEnv == 1 ? vec3(0.015, 0.045, 0.060) : vec3(0.010, 0.012, 0.018));
    vec3 hi = uEnv == 2 ? vec3(0.10, 0.05, 0.05) : (uEnv == 1 ? vec3(0.05, 0.12, 0.15) : vec3(0.035, 0.042, 0.060));
    float n = fbm(vec3(w * 1.3, uTime * 0.05));
    return mix(deep, hi, smoothstep(0.3, 0.8, n) * 0.6 + 0.2);
}

float capThickness(vec3 q, int own) {
    vec4 I = uInfo[own];
    float ang = I.x * 6.2831 + uSwirlT * 0.15;
    float cs = cos(ang), sn = sin(ang);
    vec3 qr = vec3(cs * q.x - sn * q.y, sn * q.x + cs * q.y, q.z);
    vec2 w = vec2(fbm(qr * 1.6 + vec3(I.x * 17.0, uSwirlT * 0.20, 0.0)),
                  fbm(qr * 1.6 + vec3(5.2, -uSwirlT * 0.17, I.x * 9.0)));
    float nz = fbm(qr * 2.2 + vec3(w * 2.5, uSwirlT * 0.1) + vec3(0.0, 0.0, -uSwirlT * 0.25));
    float f = clamp(q.z + 0.45 * (nz - 0.5), 0.0, 1.0);   // 0 at the foot of the dome, 1 at the top
    float top = max(0.03, 1.0 - uDrain);
    float base = uThick * I.y * (1.0 + 0.9 * exp(-I.z / 5.0));
    return base * mix(1.7, top, pow(f, 0.9)) * (0.8 + 0.4 * nz);
}

void main() {
    vec2 px = vec2(gl_FragCoord.x, uView.y - gl_FragCoord.y);
    vec2 p = vec2(px.x - uMap.y, uMap.z - px.y) / uMap.x;

    // The three smallest of f_i and the water (f = 0).
    float f1 = 0.0, f2 = 1e9, f3 = 1e9;
    int i1 = -1, i2 = -1, i3 = -1;
    for (int i = 0; i < 32; i++) {
        if (i >= uN) break;
        vec2 d = p - uB[i].xy;
        float f = (dot(d, d) - uB[i].w * uB[i].w) / uB[i].w;
        if (f < f1) { f3 = f2; i3 = i2; f2 = f1; i2 = i1; f1 = f; i1 = i; }
        else if (f < f2) { f3 = f2; i3 = i2; f2 = f; i2 = i; }
        else if (f < f3) { f3 = f; i3 = i; }
    }
    vec2 g1 = i1 >= 0 ? 2.0 * (p - uB[i1].xy) / uB[i1].w : vec2(0.0);
    vec2 g2 = i2 >= 0 ? 2.0 * (p - uB[i2].xy) / uB[i2].w : vec2(0.0);
    vec2 g3 = i3 >= 0 ? 2.0 * (p - uB[i3].xy) / uB[i3].w : vec2(0.0);
    float d12 = f2 < 1e8 ? (f2 - f1) / max(length(g2 - g1), 1e-6) * uMap.x : 1e6;   // pixels
    float d13 = f3 < 1e8 ? (f3 - f1) / max(length(g3 - g1), 1e-6) * uMap.x : 1e6;

    // Liquid: thin film lines plus concave Plateau borders at the junctions.
    int own = i1 >= 0 ? i1 : (i2 >= 0 ? i2 : 0);
    float w0 = max(0.75, 0.004 * uMap.x) * uPx;
    float kb = uBorder * 1.6 * uB[own].w * uMap.x;
    float L = min(d12 - w0, sqrt(max(d12, 0.0) * max(d13, 0.0)) - kb);
    float cov = clamp(0.5 - L, 0.0, 1.0);
    float depth = clamp(-L / max(kb * 0.5, 1.0), 0.0, 1.0);

    vec3 col;
    if (i1 >= 0) {
        // The cap of bubble i1: a dome over its circle.
        vec2 q2 = (p - uB[i1].xy) / uB[i1].w;
        vec3 n = vec3(q2, sqrt(max(1.0 - dot(q2, q2), 0.0)));
        float cosi = clamp(n.z, 1e-3, 1.0);
        vec3 R = filmReflect(capThickness(n, i1), cosi);
        vec3 r = reflect(vec3(0.0, 0.0, -1.0), n);
        col = R * sky(r) + (1.0 - R) * water(p) * 0.8;
        if (i1 == uHover) col += vec3(0.04, 0.05, 0.06);
    } else {
        col = water(p);
        // A faint shadow around the raft.
        col *= 1.0 - 0.35 * exp(-d12 / (0.08 * uMap.x));
    }
    // Liquid seen from above: a bright meniscus with a darker rim.
    vec3 lq = mix(vec3(0.30, 0.33, 0.38), vec3(0.95, 0.97, 1.0), 0.55 + 0.45 * depth);
    lq *= uEnv == 2 ? vec3(1.0, 0.85, 0.75) : vec3(1.0);
    col = mix(col, lq, cov);

    col = aces(col * uExposure);
    vec2 uv = gl_FragCoord.xy / uView;
    col *= 1.0 - 0.22 * smoothstep(0.5, 1.15, length((uv - 0.5) * vec2(uView.x / uView.y, 1.0)));
    col = pow(col, vec3(1.0 / 2.2));
    col += (hash13(vec3(gl_FragCoord.xy, uTime * 60.0)) - 0.5) / 255.0;
    fragColor = vec4(col, 1.0);
}
)GLSL";

}  // namespace shaders
