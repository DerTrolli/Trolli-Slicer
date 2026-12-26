#pragma once

#include "../catch_test_macros.hpp"

#include <algorithm>
#include <limits>

namespace Catch {
namespace Matchers {
struct WithinAbsMatcher { double target, margin; bool match(double v) const { return std::abs(v - target) <= margin; } };
struct WithinRelMatcher
{
    double target, epsilon;
    bool   match(double v) const { return v == target || std::abs(v - target) <= epsilon * std::max(std::abs(v), std::abs(target)); }
};
struct EqualsMatcher { std::string target; bool match(const std::string& v) const { return v == target; } };
struct ContainsSubstringMatcher { std::string target; bool match(const std::string& v) const { return v.find(target) != std::string::npos; } };

inline WithinAbsMatcher WithinAbs(double target, double margin) { return {target, margin}; }
inline WithinRelMatcher WithinRel(double target, double epsilon = 100. * std::numeric_limits<double>::epsilon()) { return {target, epsilon}; }
inline EqualsMatcher Equals(const std::string& text) { return {text}; }
inline ContainsSubstringMatcher ContainsSubstring(const std::string& text) { return {text}; }
} // namespace Matchers
using Matchers::Equals;
} // namespace Catch
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
