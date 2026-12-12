// Terminal layouts for the Steiner tree modes.
#pragma once

#include "core/Vec.h"

#include <random>
#include <vector>

namespace points {

enum Layout { Random = 0, Clusters, RingSphere, Lattice, LadderCube, kLayoutCount };

const wchar_t* LayoutName(int layout);

// 2D layouts fill [-aspect, aspect] x [-1, 1] (z = 0); 3D layouts fill [-1, 1]^3.
std::vector<V3> Generate(int layout, int count, bool is3D, double aspect, std::mt19937& rng);

}  // namespace points
