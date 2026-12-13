#include "sim/BubbleCluster.h"

#include <algorithm>
#include <cmath>

namespace {
const double kPi = 3.14159265358979323846;
const double kGolden = 3.14159265358979323846 * (3.0 - 2.2360679774997896964);
const double kInflateSeconds = 2.2;
const double kMinRadius = 0.02;

void Perp(const V3& n, V3& e1, V3& e2) {
    V3 t = std::fabs(n.x) < 0.9 ? V3(1, 0, 0) : V3(0, 1, 0);
    e1 = Normalize(Cross(n, t));
    e2 = Cross(n, e1);
}
}  // namespace

const wchar_t* BubbleCluster::PresetName(int p, bool flat) {
    switch (p) {
    case RandomCluster: return L"Random cluster";
    case Double: return L"Double bubble";
    case Triple: return L"Triple bubble";
    case Quad: return flat ? L"Quadruple bubble" : L"Tetrahedral quad";
    case Foam: return L"Compact foam";
    case Single: return L"Single bubble";
    }
    return L"";
}

Bubble BubbleCluster::Make(const V3& c, double rFinal, double delay) {
    std::uniform_real_distribution<double> U01(0, 1);
    Bubble b;
    b.c = flat_ ? V3(c.x, c.y, 0) : c;
    b.rFinal = rFinal;
    b.delay = delay;
    b.r = kMinRadius;
    b.seed = (float)U01(rng_);
    b.thick = (float)(0.85 + 0.3 * U01(rng_));
    return b;
}

void BubbleCluster::Reset(int count, int preset, unsigned seed, bool flat) {
    rng_.seed(seed);
    flat_ = flat;
    std::uniform_real_distribution<double> U(-1, 1), U01(0, 1);
    b_.clear();
    time_ = 0;
    adj_.assign(kMax * kMax, 0);
    auto add = [&](V3 c, double R, double delay) {
        if ((int)b_.size() < Capacity()) b_.push_back(Make(c, R, delay));
    };
    // n-th root for the dimension: how a cluster's size grows with its count.
    auto root = [&](double n) { return flat_ ? std::sqrt(n) : std::cbrt(n); };
    // Random seed points in a ball (flat: a disc), kept a little apart.
    auto scatter = [&](int n, double spread, double rMin, double rMax, double delayMax) {
        for (int i = 0; i < n; ++i) {
            V3 c;
            for (int tries = 0; tries < 60; ++tries) {
                do { c = V3(U(rng_), U(rng_), flat_ ? 0.0 : U(rng_)); } while (Len2(c) > 1);
                c = c * spread;
                bool ok = true;
                for (auto& o : b_)
                    if (Len(o.c - c) < 0.35 * spread / root((double)n)) { ok = false; break; }
                if (ok) break;
            }
            add(c, rMin + (rMax - rMin) * U01(rng_), delayMax * U01(rng_));
        }
    };
    count = std::clamp(count, 1, Capacity());
    double s = flat_ ? std::clamp(std::sqrt(6.0 / count), 0.4, 1.25) : std::clamp(std::cbrt(6.0 / count), 0.55, 1.25);
    switch (preset) {
    case Single: add(V3(0, 0, 0), 1.0, 0); break;
    case Double:
        add(V3(-0.7, 0.1, 0), 0.9, 0);
        add(V3(0.8, -0.1, 0.15), 0.68, 0.35);
        break;
    case Triple:
        add(V3(-0.8, 0.2, 0), 0.8, 0);
        add(V3(0.7, 0.35, 0.1), 0.7, 0.3);
        add(V3(0.0, -0.75, -0.2), 0.6, 0.6);
        break;
    case Quad:
        if (flat_) {
            // Four bubbles around a square: they settle into the planar four-bubble cluster.
            const V3 q[4] = {V3(1, 0.2, 0), V3(-0.2, 1, 0), V3(-1, -0.2, 0), V3(0.2, -1, 0)};
            for (int i = 0; i < 4; ++i) add(q[i] * 0.8, 0.62 + 0.04 * i, 0.25 * i);
        } else {
            const V3 t[4] = {V3(1, 1, 1), V3(1, -1, -1), V3(-1, 1, -1), V3(-1, -1, 1)};
            for (int i = 0; i < 4; ++i) add(t[i] * 0.75, 0.62 + 0.03 * i, 0.25 * i);
        }
        break;
    case Foam: scatter(count, 1.2 * root((double)count) * 0.5 * s, 0.42 * s, 0.56 * s, 0.6); break;
    default:
    case RandomCluster: scatter(count, 2.2 * root((double)count) * 0.5 * s + 0.6, 0.38 * s, 0.85 * s, 1.6); break;
    }
    Measure();
}

double BubbleCluster::TargetVolume(const Bubble& b) const {
    double t = std::clamp((b.age - b.delay) / kInflateSeconds, 0.0, 1.0);
    double s = t * t * (3 - 2 * t);
    if (flat_) return std::max(kPi * kMinRadius * kMinRadius, kPi * b.rFinal * b.rFinal * s);
    double vFinal = 4.0 / 3.0 * kPi * b.rFinal * b.rFinal * b.rFinal;
    double vMin = 4.0 / 3.0 * kPi * kMinRadius * kMinRadius * kMinRadius;
    return std::max(vMin, vFinal * s);
}

// Radius of a free sphere (flat: circle) with the given volume (flat: area).
double BubbleCluster::RadiusFor(double v) const {
    return flat_ ? std::sqrt(v / kPi) : std::cbrt(3.0 * v / (4.0 * kPi));
}

double BubbleCluster::FreeArea() const {
    double a = 0;
    for (const Bubble& b : b_) {
        double r = RadiusFor(TargetVolume(b));
        a += flat_ ? 2 * kPi * r : 4 * kPi * r * r;
    }
    return a;
}

double BubbleCluster::Extent() const {
    double e = 0;
    for (const Bubble& b : b_) e = std::max(e, Len(b.c) + b.r);
    return e;
}

double BubbleCluster::MaxSpeed() const {
    double m = 0;
    for (const Bubble& b : b_) m = std::max(m, Len(b.v));
    return m;
}

// Estimates cell volumes (as a fill fraction of each ball), the area of every
// outer film and wall, and which pairs share a wall.
void BubbleCluster::Measure() {
    if (flat_) { Measure2D(); return; }
    const int N = (int)b_.size();
    std::uniform_real_distribution<double> U01(0, 1);
    adj_.assign(kMax * kMax, 0);
    area_ = 0;
    walls_ = 0;
    std::vector<char> ov(N * N, 0);
    std::vector<std::vector<int>> partners(N);
    for (int i = 0; i < N; ++i)
        for (int j = i + 1; j < N; ++j)
            if (Len(b_[j].c - b_[i].c) < b_[i].r + b_[j].r) {
                ov[i * N + j] = ov[j * N + i] = 1;
                partners[i].push_back(j);
                partners[j].push_back(i);
            }

    // Cell volumes: stratified, jittered grid over each ball's bounding cube.
    const int g = 12;
    double jx = U01(rng_), jy = U01(rng_), jz = U01(rng_);
    for (int i = 0; i < N; ++i) {
        Bubble& b = b_[i];
        if (partners[i].empty()) { b.fill = 0.6 * b.fill + 0.4; continue; }
        double h = 2 * b.r / g;
        V3 o = b.c - V3(b.r, b.r, b.r);
        int cnt = 0;
        for (int a = 0; a < g; ++a)
            for (int bb = 0; bb < g; ++bb)
                for (int c = 0; c < g; ++c) {
                    V3 p = o + V3((a + jx) * h, (bb + jy) * h, (c + jz) * h);
                    double fi = F(i, p);
                    if (fi >= 0) continue;
                    bool own = true;
                    for (int k : partners[i])
                        if (F(k, p) < fi) { own = false; break; }
                    cnt += own;
                }
        double vCell = (double)cnt / (g * g * g) * 8 * b.r * b.r * b.r;
        double phi = std::max(0.02, vCell / (4.0 / 3.0 * kPi * b.r * b.r * b.r));
        b.fill = 0.7 * b.fill + 0.3 * std::min(1.0, phi);
    }

    // Outer films: Fibonacci points on each sphere that lie outside every other ball.
    const int K = 128;
    double phase = U01(rng_) * 2 * kPi, zj = U01(rng_);
    for (int i = 0; i < N; ++i) {
        const Bubble& b = b_[i];
        double full = 4 * kPi * b.r * b.r;
        if (partners[i].empty()) { area_ += full; continue; }
        int cnt = 0;
        for (int k = 0; k < K; ++k) {
            double z = 1 - 2 * (k + zj) / K, rr = std::sqrt(std::max(0.0, 1 - z * z)), a = k * kGolden + phase;
            V3 p = b.c + V3(std::cos(a) * rr, z, std::sin(a) * rr) * b.r;
            bool out = true;
            for (int m : partners[i])
                if (Len2(p - b_[m].c) < b_[m].r * b_[m].r) { out = false; break; }
            cnt += out;
        }
        area_ += full * cnt / K;
    }

    // Walls f_i = f_j: sample the disc spanning the two spheres' intersection
    // circle and lift each sample onto the wall sphere (area scaled by 1/cos).
    const int KW = 64;
    for (int i = 0; i < N; ++i)
        for (int j : partners[i]) {
            if (j < i) continue;
            const Bubble &bi = b_[i], &bj = b_[j];
            V3 dv = bj.c - bi.c;
            double d = Len(dv);
            if (d < 1e-9) continue;
            V3 n = dv / d;
            double a = (d * d + bi.r * bi.r - bj.r * bj.r) / (2 * d);
            double rho2 = bi.r * bi.r - a * a;
            if (rho2 <= 1e-12) continue;   // one ball inside the other
            double rho = std::sqrt(rho2);
            V3 C = bi.c + n * a, e1, e2;
            Perp(n, e1, e2);
            double A = 1.0 / bi.r - 1.0 / bj.r;
            bool planar = std::fabs(A) < 1e-9;
            V3 W;
            double Rw = 0;
            if (!planar) {
                W = (bi.c / bi.r - bj.c / bj.r) / A;
                double K0 = Len2(bi.c) / bi.r - bi.r - Len2(bj.c) / bj.r + bj.r;
                Rw = std::sqrt(std::max(1e-18, Len2(W) - K0 / A));
            }
            int cnt = 0;
            double sum = 0;
            for (int k = 0; k < KW; ++k) {
                double rr = rho * std::sqrt((k + 0.5) / KW), th = k * kGolden + phase;
                V3 q = C + (e1 * std::cos(th) + e2 * std::sin(th)) * rr, p = q;
                double cw = 1;
                if (!planar) {
                    V3 w = q - W;
                    double bq = Dot(w, n), disc = bq * bq - (Len2(w) - Rw * Rw);
                    if (disc < 0) continue;
                    double s = std::sqrt(disc), h1 = -bq + s, h2 = -bq - s;
                    p = q + n * (std::fabs(h1) < std::fabs(h2) ? h1 : h2);
                    cw = std::max(0.2, std::fabs(Dot((p - W) / Rw, n)));
                }
                double fi = F(i, p);
                bool ok = true;
                for (int m : partners[i])
                    if (m != j && F(m, p) < fi) { ok = false; break; }
                if (ok) { ++cnt; sum += 1.0 / cw; }
            }
            area_ += kPi * rho2 / KW * sum;
            if (cnt > 0) {
                adj_[i * kMax + j] = adj_[j * kMax + i] = 1;
                ++walls_;
            }
        }
}

// The flat version of Measure: cell areas as a fraction of each disc, the
// length of every outer arc and every wall arc, and which pairs share a wall.
void BubbleCluster::Measure2D() {
    const int N = (int)b_.size();
    std::uniform_real_distribution<double> U01(0, 1);
    adj_.assign(kMax * kMax, 0);
    area_ = 0;
    walls_ = 0;
    std::vector<std::vector<int>> partners(N);
    for (int i = 0; i < N; ++i)
        for (int j = i + 1; j < N; ++j)
            if (Len(b_[j].c - b_[i].c) < b_[i].r + b_[j].r) {
                partners[i].push_back(j);
                partners[j].push_back(i);
            }

    // Cell areas: stratified, jittered grid over each disc's bounding square.
    const int g = 24;
    double jx = U01(rng_), jy = U01(rng_);
    for (int i = 0; i < N; ++i) {
        Bubble& b = b_[i];
        if (partners[i].empty()) { b.fill = 0.6 * b.fill + 0.4; continue; }
        double h = 2 * b.r / g;
        V3 o = b.c - V3(b.r, b.r, 0);
        int cnt = 0;
        for (int a = 0; a < g; ++a)
            for (int bb = 0; bb < g; ++bb) {
                V3 p = o + V3((a + jx) * h, (bb + jy) * h, 0);
                double fi = F(i, p);
                if (fi >= 0) continue;
                bool own = true;
                for (int k : partners[i])
                    if (F(k, p) < fi) { own = false; break; }
                cnt += own;
            }
        double aCell = (double)cnt / (g * g) * 4 * b.r * b.r;
        double phi = std::max(0.02, aCell / (kPi * b.r * b.r));
        b.fill = 0.7 * b.fill + 0.3 * std::min(1.0, phi);
    }

    // Outer arcs: evenly spaced points on each circle that lie outside every other disc.
    const int K = 128;
    double phase = U01(rng_) * 2 * kPi / K;
    for (int i = 0; i < N; ++i) {
        const Bubble& b = b_[i];
        double full = 2 * kPi * b.r;
        if (partners[i].empty()) { area_ += full; continue; }
        int cnt = 0;
        for (int k = 0; k < K; ++k) {
            double a = 2 * kPi * k / K + phase;
            V3 p = b.c + V3(std::cos(a), std::sin(a), 0) * b.r;
            bool out = true;
            for (int m : partners[i])
                if (Len2(p - b_[m].c) < b_[m].r * b_[m].r) { out = false; break; }
            cnt += out;
        }
        area_ += full * cnt / K;
    }

    // Walls f_i = f_j: sample the chord between the two circles' crossing points
    // and lift each sample onto the wall circle (length scaled by 1/cos).
    const int KW = 48;
    double sj = U01(rng_);
    for (int i = 0; i < N; ++i)
        for (int j : partners[i]) {
            if (j < i) continue;
            const Bubble &bi = b_[i], &bj = b_[j];
            V3 dv = bj.c - bi.c;
            double d = Len(dv);
            if (d < 1e-9) continue;
            V3 n = dv / d, e(-n.y, n.x, 0);
            double a = (d * d + bi.r * bi.r - bj.r * bj.r) / (2 * d);
            double rho2 = bi.r * bi.r - a * a;
            if (rho2 <= 1e-12) continue;   // one disc inside the other
            double rho = std::sqrt(rho2);
            V3 C = bi.c + n * a;
            double A = 1.0 / bi.r - 1.0 / bj.r;
            bool straight = std::fabs(A) < 1e-9;
            V3 W;
            double Rw = 0;
            if (!straight) {
                W = (bi.c / bi.r - bj.c / bj.r) / A;
                double K0 = Len2(bi.c) / bi.r - bi.r - Len2(bj.c) / bj.r + bj.r;
                Rw = std::sqrt(std::max(1e-18, Len2(W) - K0 / A));
            }
            int cnt = 0;
            double sum = 0;
            for (int k = 0; k < KW; ++k) {
                double s = rho * (2 * (k + sj) / KW - 1);
                V3 q = C + e * s, p = q;
                double cw = 1;
                if (!straight) {
                    V3 w = q - W;
                    double bq = Dot(w, n), disc = bq * bq - (Len2(w) - Rw * Rw);
                    if (disc < 0) continue;
                    double sq = std::sqrt(disc), h1 = -bq + sq, h2 = -bq - sq;
                    p = q + n * (std::fabs(h1) < std::fabs(h2) ? h1 : h2);
                    cw = std::max(0.2, std::fabs(Dot((p - W) / Rw, n)));
                }
                double fi = F(i, p);
                bool ok = true;
                for (int m : partners[i])
                    if (m != j && F(m, p) < fi) { ok = false; break; }
                if (ok) { ++cnt; sum += 1.0 / cw; }
            }
            area_ += 2 * rho / KW * sum;
            if (cnt > 0) {
                adj_[i * kMax + j] = adj_[j * kMax + i] = 1;
                ++walls_;
            }
        }
}

void BubbleCluster::Substep(double h, double cohesion, double drift) {
    const int N = (int)b_.size();
    time_ += h;
    for (Bubble& b : b_) {
        b.age += h;
        // Radius that gives the target volume at the current fill fraction.
        double want = RadiusFor(TargetVolume(b) / std::max(0.05, b.fill));
        b.r += (want - b.r) * std::min(1.0, h * 8);
        b.r = std::max(kMinRadius, b.r);
    }

    std::vector<V3> force(N);
    std::vector<char> hasNb(N, 0);
    for (int i = 0; i < N; ++i)
        for (int j = i + 1; j < N; ++j) {
            Bubble &bi = b_[i], &bj = b_[j];
            V3 dv = bj.c - bi.c;
            double d = Len(dv);
            V3 dir = d > 1e-9 ? dv / d : Normalize(V3(std::sin(i * 1.7 + j), std::cos(j * 2.3 + i), flat_ ? 0.0 : 0.3));
            double deq = std::sqrt(bi.r * bi.r + bj.r * bj.r - bi.r * bj.r);
            double f = 0;
            if (adj_[i * kMax + j] || d < deq) {
                f = 10.0 * (d - deq);   // Plateau spring: 120-degree junctions at rest
                hasNb[i] = hasNb[j] = 1;
            } else if (cohesion > 0) {
                double gap = d - (bi.r + bj.r);
                f = 1.5 * cohesion * std::exp(-std::max(gap, 0.0) / (0.5 * (bi.r + bj.r)));
                if (gap < 0) f *= 0.3;   // already overlapping but separated by other bubbles
            }
            force[i] += dir * f;
            force[j] -= dir * f;
        }

    V3 cen;
    double wsum = 0;
    for (const Bubble& b : b_) {
        double w = flat_ ? b.r * b.r : b.r * b.r * b.r;
        cen += b.c * w;
        wsum += w;
    }
    if (wsum > 0) cen = cen / wsum;
    for (int i = 0; i < N; ++i) {
        Bubble& b = b_[i];
        if (!hasNb[i] && N > 1) force[i] += Normalize(cen - b.c) * (0.6 * cohesion);
        double s = b.seed * 20.0;
        V3 wind = flat_ ? V3(std::sin(time_ * 0.5 + s), std::cos(time_ * 0.43 + 0.7 * s), 0)
                        : V3(std::sin(time_ * 0.5 + s), 0.5 * std::sin(time_ * 0.37 + 1.3 * s), std::cos(time_ * 0.43 + 0.7 * s));
        force[i] += wind * (0.4 * drift);
        double m = 0.4 + b.r;
        b.v += force[i] * (h / m);
        b.v *= std::exp(-3.5 * h);
        b.c += b.v * h;
        if (flat_) b.c.z = b.v.z = 0;
    }
    // Keep the cluster centred.
    V3 shift = cen * std::min(1.0, h * 1.5);
    for (Bubble& b : b_) b.c -= shift;
}

void BubbleCluster::Step(double dt, double cohesion, double drift) {
    if (b_.empty()) return;
    int n = std::max(1, (int)std::ceil(dt / (1.0 / 120.0)));
    double h = dt / n;
    for (int i = 0; i < n; ++i) {
        Measure();
        Substep(h, cohesion, drift);
    }
}

void BubbleCluster::Add() {
    if ((int)b_.size() >= Capacity()) return;
    std::uniform_real_distribution<double> U(-1, 1), U01(0, 1);
    double rm = 0;
    for (const Bubble& b : b_) rm += b.rFinal;
    rm = b_.empty() ? 0.7 : rm / b_.size();
    V3 dir = Normalize(flat_ ? V3(U(rng_), U(rng_), 0) + V3(1e-6, 0, 0) : V3(U(rng_), U(rng_) * 0.6, U(rng_)));
    b_.push_back(Make(dir * (Extent() + rm * 1.2), rm * (0.7 + 0.5 * U01(rng_)), 0));
}

void BubbleCluster::AddAt(const V3& p) {
    if ((int)b_.size() >= Capacity()) return;
    std::uniform_real_distribution<double> U01(0, 1);
    double rm = 0;
    for (const Bubble& b : b_) rm += b.rFinal;
    rm = b_.empty() ? 0.7 : rm / b_.size();
    b_.push_back(Make(p, rm * (0.7 + 0.5 * U01(rng_)), 0));
}

int BubbleCluster::PickPoint(const V3& p) const {
    int idx = -1;
    double m = 0;
    for (int i = 0; i < (int)b_.size(); ++i) {
        double f = F(i, p);
        if (f < m) { m = f; idx = i; }
    }
    return idx;
}

void BubbleCluster::Pop(int index) {
    if (index < 0 || index >= (int)b_.size()) return;
    b_.erase(b_.begin() + index);
    adj_.assign(kMax * kMax, 0);
    Measure();
}

int BubbleCluster::Pick(const V3& ro, const V3& rd) const {
    double best = 1e300;
    for (const Bubble& b : b_) {
        V3 oc = ro - b.c;
        double bb = Dot(oc, rd), cc = Len2(oc) - b.r * b.r, disc = bb * bb - cc;
        if (disc < 0) continue;
        double s = std::sqrt(disc), t = -bb - s;
        if (t < 1e-6) t = -bb + s;
        if (t > 1e-6 && t < best) best = t;
    }
    if (best >= 1e300) return -1;
    V3 p = ro + rd * (best + 1e-4);
    int idx = -1;
    double m = 0;
    for (int i = 0; i < (int)b_.size(); ++i) {
        double f = F(i, p);
        if (f < m) { m = f; idx = i; }
    }
    return idx;
}
