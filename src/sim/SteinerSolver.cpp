#include "sim/SteinerSolver.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

const double kPi = 3.14159265358979323846;

template <class T>
T Clamp(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Closest points between segments p1-q1 and p2-q2 (Ericson, Real-Time Collision Detection 5.1.9).
double ClosestSegSeg(const V3& p1, const V3& q1, const V3& p2, const V3& q2, double& s, double& t) {
    V3 d1 = q1 - p1, d2 = q2 - p2, r = p1 - p2;
    double a = Dot(d1, d1), e = Dot(d2, d2), f = Dot(d2, r);
    const double eps = 1e-24;
    if (a <= eps && e <= eps) {
        s = t = 0;
    } else if (a <= eps) {
        s = 0;
        t = Clamp(f / e, 0.0, 1.0);
    } else {
        double c = Dot(d1, r);
        if (e <= eps) {
            t = 0;
            s = Clamp(-c / a, 0.0, 1.0);
        } else {
            double b = Dot(d1, d2), denom = a * e - b * b;
            s = denom > eps ? Clamp((b * f - c * e) / denom, 0.0, 1.0) : 0.0;
            t = (b * s + f) / e;
            if (t < 0) { t = 0; s = Clamp(-c / a, 0.0, 1.0); }
            else if (t > 1) { t = 1; s = Clamp((b - c) / a, 0.0, 1.0); }
        }
    }
    return Len((p1 + d1 * s) - (p2 + d2 * t));
}

}  // namespace

// --- Graph helpers ---------------------------------------------------------

void SteinerSolver::AddEdge(int a, int b) {
    adj_[a].push_back(b);
    adj_[b].push_back(a);
}

void SteinerSolver::RemoveEdge(int a, int b) {
    auto& A = adj_[a];
    A.erase(std::remove(A.begin(), A.end(), b), A.end());
    auto& B = adj_[b];
    B.erase(std::remove(B.begin(), B.end(), a), B.end());
}

bool SteinerSolver::HasEdge(int a, int b) const {
    return std::find(adj_[a].begin(), adj_[a].end(), b) != adj_[a].end();
}

int SteinerSolver::SplitAt(int i, int j, double t) {
    int s = (int)pos_.size();
    pos_.push_back(pos_[i] + (pos_[j] - pos_[i]) * t);
    adj_.emplace_back();
    RemoveEdge(i, j);
    AddEdge(i, s);
    AddEdge(s, j);
    return s;
}

void SteinerSolver::Edges(std::vector<std::pair<int, int>>& out) const {
    out.clear();
    for (int i = 0; i < (int)adj_.size(); ++i)
        for (int j : adj_[i])
            if (i < j) out.emplace_back(i, j);
}

double SteinerSolver::Length() const {
    double L = 0;
    for (int i = 0; i < (int)adj_.size(); ++i)
        for (int j : adj_[i])
            if (i < j) L += Len(pos_[i] - pos_[j]);
    return L;
}

double SteinerSolver::MinSteinerAngle() const {
    double best = 180;
    for (int s = nT_; s < (int)pos_.size(); ++s) {
        const auto& A = adj_[s];
        for (size_t i = 0; i < A.size(); ++i)
            for (size_t j = i + 1; j < A.size(); ++j) {
                double c = Dot(Normalize(pos_[A[i]] - pos_[s]), Normalize(pos_[A[j]] - pos_[s]));
                best = std::min(best, std::acos(Clamp(c, -1.0, 1.0)) * 180.0 / kPi);
            }
    }
    return best;
}

// --- Setup -----------------------------------------------------------------

void SteinerSolver::ComputeScale() {
    if (nT_ == 0) { scale_ = 1; return; }
    V3 lo = pos_[0], hi = pos_[0];
    for (int i = 1; i < nT_; ++i) {
        lo = V3(std::min(lo.x, pos_[i].x), std::min(lo.y, pos_[i].y), std::min(lo.z, pos_[i].z));
        hi = V3(std::max(hi.x, pos_[i].x), std::max(hi.y, pos_[i].y), std::max(hi.z, pos_[i].z));
    }
    scale_ = std::max(1e-6, Len(hi - lo));
}

// Prim's algorithm on the terminals; edges are then sorted by length so that
// growing them in order looks like Kruskal's algorithm merging a forest.
void SteinerSolver::ComputeMst() {
    mst_.clear();
    mstLen_ = 0;
    int n = nT_;
    if (n < 2) return;
    std::vector<double> best(n, std::numeric_limits<double>::infinity());
    std::vector<int> from(n, -1);
    std::vector<char> in(n, 0);
    best[0] = 0;
    for (int it = 0; it < n; ++it) {
        int u = -1;
        for (int v = 0; v < n; ++v)
            if (!in[v] && (u < 0 || best[v] < best[u])) u = v;
        in[u] = 1;
        if (from[u] >= 0) {
            mst_.emplace_back(from[u], u);
            mstLen_ += std::sqrt(best[u]);
        }
        for (int v = 0; v < n; ++v) {
            if (in[v]) continue;
            double d = Len2(pos_[u] - pos_[v]);
            if (d < best[v]) { best[v] = d; from[v] = u; }
        }
    }
    std::sort(mst_.begin(), mst_.end(), [&](const std::pair<int, int>& a, const std::pair<int, int>& b) {
        return Len2(pos_[a.first] - pos_[a.second]) < Len2(pos_[b.first] - pos_[b.second]);
    });
}

void SteinerSolver::Reset(const std::vector<V3>& terminals) {
    pos_ = terminals;
    nT_ = (int)terminals.size();
    adj_.assign(nT_, {});
    ComputeScale();
    ComputeMst();
    grown_ = 0;
    stable_ = 0;
    trials_ = improvements_ = 0;
    phase_ = nT_ >= 2 ? Phase::Growing : Phase::Empty;
}

void SteinerSolver::RestartFromMst() {
    std::vector<V3> t(pos_.begin(), pos_.begin() + nT_);
    Reset(t);
}

// --- Optimisation steps ----------------------------------------------------

// One Gauss-Seidel sweep of damped Weiszfeld steps. Returns the largest move.
double SteinerSolver::Relax(double alpha) {
    double maxMove = 0;
    for (int s = nT_; s < (int)pos_.size(); ++s) {
        const auto& A = adj_[s];
        if (A.empty()) continue;
        V3 num;
        double den = 0;
        bool snap = false;
        V3 snapTo;
        for (int nb : A) {
            double l = Len(pos_[nb] - pos_[s]);
            if (l < 1e-14) { snap = true; snapTo = pos_[nb]; break; }
            double w = 1.0 / l;
            num += pos_[nb] * w;
            den += w;
        }
        V3 target = snap ? snapTo : num / den;
        V3 np = pos_[s] + (target - pos_[s]) * alpha;
        maxMove = std::max(maxMove, Len(np - pos_[s]));
        pos_[s] = np;
    }
    return maxMove;
}

// Removes Steiner points with fewer than three edges and merges those that
// reached a neighbour, then renumbers the nodes.
void SteinerSolver::Cleanup() {
    const double eps = 1e-5 * scale_;
    int N = (int)pos_.size();
    std::vector<char> dead(N, 0);
    bool any = false, changed = true;
    while (changed) {
        changed = false;
        for (int s = nT_; s < N; ++s) {
            if (dead[s]) continue;
            std::vector<int> A = adj_[s];
            if (A.size() <= 1) {
                for (int nb : A) RemoveEdge(s, nb);
                dead[s] = 1;
                any = changed = true;
            } else if (A.size() == 2) {
                RemoveEdge(s, A[0]);
                RemoveEdge(s, A[1]);
                if (!HasEdge(A[0], A[1])) AddEdge(A[0], A[1]);
                dead[s] = 1;
                any = changed = true;
            } else {
                int target = -1;
                for (int nb : A)
                    if (Len2(pos_[nb] - pos_[s]) < eps * eps) { target = nb; break; }
                if (target >= 0) {
                    for (int m : A) RemoveEdge(s, m);
                    for (int m : A)
                        if (m != target && !HasEdge(target, m)) AddEdge(target, m);
                    dead[s] = 1;
                    any = changed = true;
                }
            }
        }
    }
    if (!any) return;
    std::vector<int> map(N, -1);
    int k = 0;
    for (int i = 0; i < N; ++i)
        if (!dead[i]) map[i] = k++;
    std::vector<V3> np(k);
    std::vector<std::vector<int>> na(k);
    for (int i = 0; i < N; ++i) {
        if (dead[i]) continue;
        np[map[i]] = pos_[i];
        auto& out = na[map[i]];
        out.reserve(adj_[i].size());
        for (int j : adj_[i]) out.push_back(map[j]);
    }
    pos_.swap(np);
    adj_.swap(na);
}

// Inserts a Steiner point wherever two edges meet at less than 120 degrees
// (at terminals and at Steiner points with four or more edges).
int SteinerSolver::Insert(int maxCount, double sproutFrac) {
    struct Cand { double c; int v, a, b; };
    std::vector<Cand> cands;
    const double thr = std::cos((120.0 - 0.5) * kPi / 180.0);
    int N = (int)pos_.size();
    for (int v = 0; v < N; ++v) {
        const auto& A = adj_[v];
        if (A.size() < 2 || (v >= nT_ && A.size() <= 3)) continue;
        double best = -2;
        int ba = -1, bb = -1;
        for (size_t i = 0; i < A.size(); ++i) {
            V3 ui = Normalize(pos_[A[i]] - pos_[v]);
            for (size_t j = i + 1; j < A.size(); ++j) {
                double c = Dot(ui, Normalize(pos_[A[j]] - pos_[v]));
                if (c > best) { best = c; ba = A[i]; bb = A[j]; }
            }
        }
        if (best > thr) cands.push_back({best, v, ba, bb});
    }
    std::sort(cands.begin(), cands.end(), [](const Cand& x, const Cand& y) { return x.c > y.c; });
    std::vector<char> touched(N, 0);
    int done = 0;
    for (const Cand& c : cands) {
        if (done >= maxCount) break;
        if (touched[c.v] || touched[c.a] || touched[c.b]) continue;
        V3 pv = pos_[c.v];
        double la = Len(pos_[c.a] - pv), lb = Len(pos_[c.b] - pv);
        V3 dir = Normalize(Normalize(pos_[c.a] - pv) + Normalize(pos_[c.b] - pv));
        double L = std::min(la, lb);
        double dist = std::min(std::max(L * sproutFrac, 5e-5 * scale_), 0.5 * L);
        int s = (int)pos_.size();
        pos_.push_back(pv + dir * dist);
        adj_.emplace_back();
        RemoveEdge(c.v, c.a);
        RemoveEdge(c.v, c.b);
        AddEdge(s, c.v);
        AddEdge(s, c.a);
        AddEdge(s, c.b);
        touched[c.v] = touched[c.a] = touched[c.b] = 1;
        ++done;
    }
    return done;
}

void SteinerSolver::Converge(int maxRounds) {
    for (int r = 0; r < maxRounds; ++r) {
        double mv = 0;
        for (int k = 0; k < 6; ++k) mv = std::max(mv, Relax(1.0));
        Cleanup();
        int ins = Insert(1 << 30, 0.06);
        if (ins == 0 && mv < 1e-7 * scale_) break;
    }
}

// One topology-search attempt: cut an edge (longer edges are likelier),
// reconnect the two parts by one of their three shortest links, re-optimise,
// and keep the result only if the tree is shorter.
bool SteinerSolver::Trial() {
    std::vector<std::pair<int, int>> E;
    Edges(E);
    if (E.size() < 2) return false;
    std::vector<V3> savePos = pos_;
    std::vector<std::vector<int>> saveAdj = adj_;
    double L0 = Length();

    double tot = 0;
    for (auto& e : E) tot += Len(pos_[e.first] - pos_[e.second]);
    double pick = std::uniform_real_distribution<double>(0, tot)(rng_);
    size_t ei = 0;
    for (; ei + 1 < E.size(); ++ei) {
        pick -= Len(pos_[E[ei].first] - pos_[E[ei].second]);
        if (pick <= 0) break;
    }
    RemoveEdge(E[ei].first, E[ei].second);
    Cleanup();

    int N = (int)pos_.size();
    std::vector<int> comp(N, 1);
    {
        std::vector<int> stack = {0};
        comp[0] = 0;
        while (!stack.empty()) {
            int u = stack.back();
            stack.pop_back();
            for (int v : adj_[u])
                if (comp[v] != 0) { comp[v] = 0; stack.push_back(v); }
        }
    }
    struct El { int i, j; };
    std::vector<El> A, B;
    for (int i = 0; i < N; ++i) {
        if (adj_[i].empty()) (comp[i] == 0 ? A : B).push_back({i, i});
        for (int j : adj_[i])
            if (i < j) (comp[i] == 0 ? A : B).push_back({i, j});
    }
    if (!A.empty() && !B.empty()) {
        struct Cn { double d; El a, b; double s, t; };
        Cn top[3];
        int nTop = 0;
        for (const El& ea : A)
            for (const El& eb : B) {
                double s, t;
                double d = ClosestSegSeg(pos_[ea.i], pos_[ea.j], pos_[eb.i], pos_[eb.j], s, t);
                if (nTop < 3 || d < top[nTop - 1].d) {
                    int k = nTop < 3 ? nTop++ : 2;
                    top[k] = {d, ea, eb, s, t};
                    while (k > 0 && top[k].d < top[k - 1].d) { std::swap(top[k], top[k - 1]); --k; }
                }
            }
        double u = std::uniform_real_distribution<double>(0, 1)(rng_);
        int idx = u < 0.5 ? 0 : (u < 0.8 ? 1 : 2);
        if (idx >= nTop) idx = nTop - 1;
        const Cn& c = top[idx];
        auto endpoint = [&](const El& e, double t) {
            if (e.i == e.j || t < 0.02) return e.i;
            if (t > 0.98) return e.j;
            return SplitAt(e.i, e.j, t);
        };
        int na = endpoint(c.a, c.s);
        int nb = endpoint(c.b, c.t);
        if (na != nb && !HasEdge(na, nb)) AddEdge(na, nb);
    }
    Converge(80);
    ++trials_;
    if (Length() < L0 - 1e-9 * scale_) {
        ++improvements_;
        return true;
    }
    pos_.swap(savePos);
    adj_.swap(saveAdj);
    return false;
}

void SteinerSolver::Frame(int relaxIters, bool search, int trials) {
    if (phase_ == Phase::Empty) return;
    if (phase_ == Phase::Growing) {
        size_t per = std::max<size_t>(1, mst_.size() / 45);
        for (size_t k = 0; k < per && grown_ < mst_.size(); ++k, ++grown_)
            AddEdge(mst_[grown_].first, mst_[grown_].second);
        if (grown_ >= mst_.size()) { phase_ = Phase::Relaxing; stable_ = 0; }
        return;
    }
    double mv = 0;
    for (int i = 0; i < relaxIters; ++i) {
        mv = std::max(mv, Relax(0.35));
        Cleanup();
    }
    int ins = Insert(std::max(1, nT_ / 10), 0.06);
    bool still = ins == 0 && mv < 2e-6 * scale_;
    stable_ = still ? stable_ + 1 : 0;
    if (stable_ >= 3) {
        if (search) {
            phase_ = Phase::Searching;
            for (int i = 0; i < trials; ++i) Trial();
        } else {
            phase_ = Phase::Converged;
        }
    } else {
        phase_ = Phase::Relaxing;
    }
}

// --- Editing ---------------------------------------------------------------

int SteinerSolver::NearestTerminal(const V3& p, double maxDist) const {
    int best = -1;
    double bd = maxDist * maxDist;
    for (int i = 0; i < nT_; ++i) {
        double d = Len2(pos_[i] - p);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

void SteinerSolver::MoveTerminal(int i, const V3& p) {
    if (i < 0 || i >= nT_) return;
    pos_[i] = p;
    if (phase_ == Phase::Growing) {
        ComputeMst();
        adj_.assign(nT_, {});
        pos_.resize(nT_);
        for (auto& e : mst_) AddEdge(e.first, e.second);
        grown_ = mst_.size();
    } else {
        ComputeMst();
    }
    ComputeScale();
    phase_ = Phase::Relaxing;
    stable_ = 0;
}

void SteinerSolver::AddTerminal(const V3& p) {
    if (phase_ == Phase::Growing || phase_ == Phase::Empty || nT_ < 2) {
        std::vector<V3> t(pos_.begin(), pos_.begin() + nT_);
        t.push_back(p);
        Reset(t);
        return;
    }
    int N = (int)pos_.size();
    auto remap = [&](int i) { return i >= nT_ ? i + 1 : i; };
    std::vector<V3> np(N + 1);
    std::vector<std::vector<int>> na(N + 1);
    for (int i = 0; i < N; ++i) {
        np[remap(i)] = pos_[i];
        for (int j : adj_[i]) na[remap(i)].push_back(remap(j));
    }
    int t = nT_;
    np[t] = p;
    pos_.swap(np);
    adj_.swap(na);
    ++nT_;
    // Join the new terminal to the closest point of the tree.
    std::vector<std::pair<int, int>> E;
    Edges(E);
    double bestD = 1e300, bestT = 0;
    int bi = -1, bj = -1;
    for (auto& e : E) {
        double s, u;
        double d = ClosestSegSeg(p, p, pos_[e.first], pos_[e.second], s, u);
        if (d < bestD) { bestD = d; bestT = u; bi = e.first; bj = e.second; }
    }
    if (bi >= 0) {
        int node = bestT < 0.02 ? bi : (bestT > 0.98 ? bj : SplitAt(bi, bj, bestT));
        AddEdge(t, node);
    }
    ComputeScale();
    ComputeMst();
    phase_ = Phase::Relaxing;
    stable_ = 0;
}

void SteinerSolver::RemoveTerminal(int i) {
    if (i < 0 || i >= nT_ || nT_ <= 2) return;
    if (phase_ == Phase::Growing || phase_ == Phase::Empty) {
        std::vector<V3> t;
        for (int k = 0; k < nT_; ++k)
            if (k != i) t.push_back(pos_[k]);
        Reset(t);
        return;
    }
    // The removed terminal becomes a free Steiner point at the end of the list.
    int N = (int)pos_.size();
    std::vector<int> map(N);
    int k = 0;
    for (int a = 0; a < N; ++a)
        if (a != i) map[a] = k++;
    map[i] = N - 1;
    std::vector<V3> np(N);
    std::vector<std::vector<int>> na(N);
    for (int a = 0; a < N; ++a) {
        np[map[a]] = pos_[a];
        for (int b : adj_[a]) na[map[a]].push_back(map[b]);
    }
    pos_.swap(np);
    adj_.swap(na);
    --nT_;
    Cleanup();
    ComputeScale();
    ComputeMst();
    phase_ = Phase::Relaxing;
    stable_ = 0;
}
