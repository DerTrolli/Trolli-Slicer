// Trolli Slicer: stand-in for the one Catch2 matcher the gradient tests use (see ../catch_test_macros.hpp).
#pragma once

#include <cmath>

namespace Catch {
namespace Matchers {

struct WithinAbsMatcher
{
    double target;
    double margin;
    bool   match(double value) const { return std::abs(value - target) <= margin; }
};

inline WithinAbsMatcher WithinAbs(double target, double margin) { return {target, margin}; }

} // namespace Matchers
} // namespace Catch
