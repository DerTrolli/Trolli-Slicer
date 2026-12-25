#pragma once

#ifndef libslic3r_TriangleMeshDeal_hpp_
#define libslic3r_TriangleMeshDeal_hpp_

#include "TriangleMesh.hpp"

#include <vector>

namespace Slic3r {
// Trolli Slicer: the result of a subdivision before it is smoothed. Its triangles lie in the old ones and have the same
// numbers as those of the result, so paint can be carried over to it.
struct FlatSubdivision
{
    indexed_triangle_set its;
    std::vector<int>     parents; // the old triangle of each new one
};

class TriangleMeshDeal
{
public:
    static TriangleMesh smooth_triangle_mesh(const TriangleMesh& mesh, bool& ok, FlatSubdivision* flat = nullptr);
};
} // namespace Slic3r

#endif // libslic3r_TriangleMeshDeal_hpp_
