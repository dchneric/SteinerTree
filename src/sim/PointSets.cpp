#include "sim/PointSets.h"

#include <algorithm>
#include <cmath>

namespace points {

namespace {
const double kPi = 3.14159265358979323846;
}

const wchar_t* LayoutName(int layout) {
    switch (layout) {
    case Random: return L"Random";
    case Clusters: return L"Clusters";
    case RingSphere: return L"Ring / sphere";
    case Lattice: return L"Jittered lattice";
    case LadderCube: return L"Ladder / cube frame";
    }
    return L"";
}

std::vector<V3> Generate(int layout, int count, bool is3D, double aspect, std::mt19937& rng) {
    std::uniform_real_distribution<double> U(-1.0, 1.0);
    std::normal_distribution<double> G(0.0, 1.0);
    count = std::max(2, count);
    const double ax = is3D ? 1.0 : aspect;   // x half-extent
    std::vector<V3> p;
    p.reserve(count);
    auto clampIn = [&](V3 v) {
        v.x = std::clamp(v.x, -ax, ax);
        v.y = std::clamp(v.y, -1.0, 1.0);
        v.z = is3D ? std::clamp(v.z, -1.0, 1.0) : 0.0;
        return v;
    };

    switch (layout) {
    default:
    case Random:
        for (int i = 0; i < count; ++i) p.push_back(V3(U(rng) * ax, U(rng), is3D ? U(rng) : 0.0));
        break;

    case Clusters: {
        int k = std::max(2, (int)std::round(std::sqrt(count / 2.0)));
        std::vector<V3> centres;
        for (int c = 0; c < k; ++c) centres.push_back(V3(U(rng) * ax * 0.75, U(rng) * 0.75, is3D ? U(rng) * 0.75 : 0.0));
        double sd = is3D ? 0.16 : 0.13;
        for (int i = 0; i < count; ++i) {
            const V3& c = centres[i % k];
            p.push_back(clampIn(c + V3(G(rng), G(rng), is3D ? G(rng) : 0.0) * sd));
        }
        break;
    }

    case RingSphere:
        if (!is3D) {
            // Points on a circle; every fourth one pulled inwards for variety.
            for (int i = 0; i < count; ++i) {
                double a = 2 * kPi * i / count + 0.02 * U(rng);
                double r = 0.92 * (i % 4 == 3 && count > 8 ? 0.55 : 1.0);
                p.push_back(V3(std::cos(a) * r, std::sin(a) * r, 0));
            }
        } else {
            // Fibonacci sphere with a little jitter.
            double ga = kPi * (3.0 - std::sqrt(5.0));
            for (int i = 0; i < count; ++i) {
                double y = 1 - 2 * (i + 0.5) / count, r = std::sqrt(1 - y * y), a = i * ga;
                V3 v(std::cos(a) * r, y, std::sin(a) * r);
                p.push_back(Normalize(v + V3(G(rng), G(rng), G(rng)) * 0.03) * 0.95);
            }
        }
        break;

    case Lattice: {
        if (!is3D) {
            int cols = std::max(2, (int)std::round(std::sqrt(count * ax)));
            int rows = std::max(2, (count + cols - 1) / cols);
            for (int i = 0; i < count; ++i) {
                int cx = i % cols, cy = i / cols;
                double x = -ax * 0.9 + 1.8 * ax * cx / std::max(1, cols - 1);
                double y = -0.9 + 1.8 * cy / std::max(1, rows - 1);
                p.push_back(clampIn(V3(x + 0.04 * U(rng), y + 0.04 * U(rng), 0)));
            }
        } else {
            int n = std::max(2, (int)std::ceil(std::cbrt((double)count)));
            for (int i = 0; i < count; ++i) {
                int cx = i % n, cy = (i / n) % n, cz = i / (n * n);
                auto c = [&](int k) { return -0.85 + 1.7 * k / std::max(1, n - 1); };
                p.push_back(clampIn(V3(c(cx), c(cy), c(cz)) + V3(U(rng), U(rng), U(rng)) * 0.04));
            }
        }
        break;
    }

    case LadderCube:
        if (!is3D) {
            // Two parallel rows with square cells: the classic "ladder", whose Steiner
            // tree zigzags between the rows through 120-degree joints.
            int half = std::max(2, count / 2);
            double s = std::min(1.8 * ax / (half - 1), 0.6);
            for (int i = 0; i < count; ++i) {
                int row = i < half ? 0 : 1, k = row == 0 ? i : i - half;
                p.push_back(V3((k - (half - 1) * 0.5) * s, row == 0 ? -0.5 * s : 0.5 * s, 0));
            }
        } else {
            // The 8 cube corners first, then points spread along the 12 edges.
            for (int i = 0; i < 8 && (int)p.size() < count; ++i)
                p.push_back(V3(i & 1 ? 0.8 : -0.8, i & 2 ? 0.8 : -0.8, i & 4 ? 0.8 : -0.8));
            int extra = count - (int)p.size();
            for (int k = 0; k < extra; ++k) {
                int e = k % 12, axis = e / 4, a = e % 4;
                double t = -0.8 + 1.6 * (((k / 12) + 1.0) / (extra / 12 + 2.0));
                double s1 = a & 1 ? 0.8 : -0.8, s2 = a & 2 ? 0.8 : -0.8;
                V3 v = axis == 0 ? V3(t, s1, s2) : (axis == 1 ? V3(s1, t, s2) : V3(s1, s2, t));
                p.push_back(v);
            }
        }
        break;
    }
    return p;
}

}  // namespace points
