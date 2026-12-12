// Euclidean Steiner minimal tree heuristic, in 2D or 3D (2D keeps z = 0).
//
// Nodes 0 .. T-1 are the fixed terminals; the rest are movable Steiner points.
// The tree starts as the minimum spanning tree (grown edge by edge, shortest
// first, as in Kruskal's algorithm), and then improves in small visible steps:
//
//   * Relax: each Steiner point moves towards the Fermat-Torricelli point of its
//     neighbours (a damped Weiszfeld step), which shortens the tree.
//   * Sprout: wherever two edges meet at a node at less than 120 degrees, a new
//     Steiner point is inserted next to that node and joined to both edges.
//   * Collapse: a Steiner point that reaches a neighbour is merged into it, and
//     one left with fewer than three edges is removed.
//
// At a fixed point every Steiner point has three edges at 120 degrees (as in a
// soap film between two plates). To escape local minima, a topology search
// then removes an edge, reconnects the two parts by their shortest link,
// re-optimises, and keeps the change only if the tree got shorter.
#pragma once

#include "core/Vec.h"

#include <random>
#include <utility>
#include <vector>

class SteinerSolver {
public:
    enum class Phase { Empty, Growing, Relaxing, Searching, Converged };

    void Reset(const std::vector<V3>& terminals);
    void RestartFromMst();

    // One animation frame. relaxIters: relaxation sweeps per frame;
    // trials: topology-search attempts per frame once the tree is stable.
    void Frame(int relaxIters, bool search, int trials);

    // Editing (2D view).
    void MoveTerminal(int i, const V3& p);
    void AddTerminal(const V3& p);
    void RemoveTerminal(int i);
    int NearestTerminal(const V3& p, double maxDist) const;

    int Terminals() const { return nT_; }
    int SteinerPoints() const { return (int)pos_.size() - nT_; }
    const std::vector<V3>& Positions() const { return pos_; }
    void Edges(std::vector<std::pair<int, int>>& out) const;
    const std::vector<std::pair<int, int>>& MstEdges() const { return mst_; }
    double Length() const;
    double MstLength() const { return mstLen_; }
    Phase GetPhase() const { return phase_; }
    long long Trials() const { return trials_; }
    long long Improvements() const { return improvements_; }
    double Scale() const { return scale_; }
    // Smallest angle (degrees) between two edges at any Steiner point; 120 when optimal.
    double MinSteinerAngle() const;

private:
    void ComputeMst();
    void ComputeScale();
    void AddEdge(int a, int b);
    void RemoveEdge(int a, int b);
    bool HasEdge(int a, int b) const;
    double Relax(double alpha);
    void Cleanup();
    int Insert(int maxCount, double sproutFrac);
    void Converge(int maxRounds);
    bool Trial();
    int SplitAt(int i, int j, double t);

    std::vector<V3> pos_;
    std::vector<std::vector<int>> adj_;
    int nT_ = 0;
    std::vector<std::pair<int, int>> mst_;
    size_t grown_ = 0;
    double mstLen_ = 0, scale_ = 1;
    Phase phase_ = Phase::Empty;
    int stable_ = 0;
    long long trials_ = 0, improvements_ = 0;
    std::mt19937 rng_{12345};
};
