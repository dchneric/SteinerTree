// Small double-precision 3-vector used by the simulations (2D work keeps z = 0).
#pragma once

#include <cmath>

struct V3 {
    double x = 0, y = 0, z = 0;
    V3() = default;
    V3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}
    V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    V3 operator*(double s) const { return {x * s, y * s, z * s}; }
    V3 operator/(double s) const { return {x / s, y / s, z / s}; }
    V3 operator-() const { return {-x, -y, -z}; }
    V3& operator+=(const V3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    V3& operator-=(const V3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    V3& operator*=(double s) { x *= s; y *= s; z *= s; return *this; }
};

inline double Dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 Cross(const V3& a, const V3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double Len2(const V3& a) { return Dot(a, a); }
inline double Len(const V3& a) { return std::sqrt(Dot(a, a)); }
inline V3 Normalize(const V3& a) {
    double l = Len(a);
    return l > 1e-300 ? a / l : V3(0, 0, 0);
}

// Column-major 4x4 float matrix helpers for OpenGL.
struct M4 {
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
};

inline M4 Mul(const M4& a, const M4& b) {
    M4 r;
    for (int c = 0; c < 4; ++c)
        for (int rr = 0; rr < 4; ++rr) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += a.m[k * 4 + rr] * b.m[c * 4 + k];
            r.m[c * 4 + rr] = s;
        }
    return r;
}

inline M4 Perspective(float fovyRad, float aspect, float zn, float zf) {
    M4 r;
    float f = 1.0f / std::tan(fovyRad * 0.5f);
    for (float& v : r.m) v = 0;
    r.m[0] = f / aspect;
    r.m[5] = f;
    r.m[10] = (zf + zn) / (zn - zf);
    r.m[11] = -1;
    r.m[14] = 2 * zf * zn / (zn - zf);
    return r;
}

inline M4 LookAt(const V3& eye, const V3& target, const V3& up) {
    V3 f = Normalize(target - eye), s = Normalize(Cross(f, up)), u = Cross(s, f);
    M4 r;
    r.m[0] = (float)s.x; r.m[4] = (float)s.y; r.m[8] = (float)s.z;
    r.m[1] = (float)u.x; r.m[5] = (float)u.y; r.m[9] = (float)u.z;
    r.m[2] = (float)-f.x; r.m[6] = (float)-f.y; r.m[10] = (float)-f.z;
    r.m[12] = (float)-Dot(s, eye);
    r.m[13] = (float)-Dot(u, eye);
    r.m[14] = (float)Dot(f, eye);
    return r;
}

// Orbit camera around a target point.
struct OrbitCamera {
    double yaw = 0.6, pitch = 0.35, dist = 3.6, fovDeg = 40;
    V3 target;
    V3 Eye() const {
        return target + V3(std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)) * dist;
    }
    // Camera basis: right, up, forward (forward points from the eye to the target).
    void Basis(V3& right, V3& up, V3& fwd) const {
        fwd = Normalize(target - Eye());
        right = Normalize(Cross(fwd, V3(0, 1, 0)));
        up = Cross(right, fwd);
    }
    // World-space ray through pixel (px, py) of a w x h view (y down).
    void Ray(double px, double py, int w, int h, V3& ro, V3& rd) const {
        V3 r, u, f;
        Basis(r, u, f);
        double t = std::tan(fovDeg * 3.14159265358979 / 360.0);
        double sx = (2.0 * px / w - 1.0) * t * (double)w / h, sy = (1.0 - 2.0 * py / h) * t;
        ro = Eye();
        rd = Normalize(f + r * sx + u * sy);
    }
};
