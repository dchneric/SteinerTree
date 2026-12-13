// Soap-bubble clusters that settle by Plateau's laws.
//
// Geometry. Bubble i is a sphere (centre c_i, radius r_i) with the normalised
// function f_i(x) = (|x - c_i|^2 - r_i^2) / r_i. A point belongs to the bubble
// with the smallest f below zero, or to the outside air when every f_i > 0.
// Every film is then a piece of a sphere: the outer film of bubble i is f_i = 0,
// and the wall between i and j is f_i = f_j, a sphere whose curvature is
// 1/r_i - 1/r_j (the Young-Laplace pressure difference). When two bubbles sit
// at the distance d^2 = r_i^2 + r_j^2 - r_i r_j, their three films meet at
// exactly 120 degrees: the standard double bubble. Because every pair of
// touching bubbles is held at that distance, triple junctions meet at 120
// degrees as Plateau's laws require.
//
// Dynamics. Bubbles start as tiny seeds at random points and are inflated to
// their target volumes. The radius of each bubble is adjusted until the volume
// of its cell (estimated by stratified Monte Carlo) matches its target, so
// squeezed bubbles bulge outwards. Touching bubbles are pulled to the 120-degree
// distance, and a weak cohesion brings separate bubbles into contact, which
// lowers the total film area. The total area is estimated by sampling every
// outer film and every wall.
//
// Flat clusters. With Reset(..., flat = true) the same model runs in the plane
// z = 0: bubbles are discs, every film is a circular arc, "volume" is area and
// "area" is total film length. The 120-degree distance is the same, because
// the angle between two circles is the angle between the spheres in any plane
// through both centres.
#pragma once

#include "core/Vec.h"

#include <random>
#include <vector>

struct Bubble {
    V3 c, v;
    double r = 0.02;          // current sphere radius
    double rFinal = 0.5;      // radius of a free sphere with the target volume
    double delay = 0;         // seconds before inflation starts
    double age = 0;           // seconds since creation
    double fill = 1;          // cell volume / ball volume (smoothed estimate)
    float seed = 0;           // film pattern seed
    float thick = 1;          // film thickness multiplier
};

class BubbleCluster {
public:
    static constexpr int kMax = 32;           // storage; see Capacity()
    static constexpr int kMax3D = 16, kMax2D = 32;
    enum Preset { RandomCluster = 0, Double, Triple, Quad, Foam, Single, kPresetCount };
    static const wchar_t* PresetName(int p, bool flat = false);

    void Reset(int count, int preset, unsigned seed, bool flat = false);
    void Step(double dt, double cohesion, double drift);
    void Add();
    void AddAt(const V3& p);                      // flat clusters: blow a bubble at p
    void Pop(int index);
    int Pick(const V3& ro, const V3& rd) const;   // bubble under a ray, or -1
    int PickPoint(const V3& p) const;             // bubble containing p, or -1

    bool Flat() const { return flat_; }
    int Capacity() const { return flat_ ? kMax2D : kMax3D; }
    const std::vector<Bubble>& Bubbles() const { return b_; }
    double Area() const { return area_; }        // film area (flat: film length)
    double FreeArea() const;     // total area if every bubble were a separate sphere (flat: circle)
    double Extent() const;       // largest |c| + r
    int Walls() const { return walls_; }
    double MaxSpeed() const;

private:
    double F(int i, const V3& p) const {
        V3 d = p - b_[i].c;
        return (Len2(d) - b_[i].r * b_[i].r) / b_[i].r;
    }
    double TargetVolume(const Bubble& b) const;
    double RadiusFor(double volume) const;
    void Measure();
    void Measure2D();
    Bubble Make(const V3& c, double rFinal, double delay);
    void Substep(double dt, double cohesion, double drift);

    std::vector<Bubble> b_;
    std::vector<char> adj_;      // kMax x kMax: the pair shares a wall
    double area_ = 0, time_ = 0;
    int walls_ = 0;
    bool flat_ = false;
    std::mt19937 rng_{7};
};
