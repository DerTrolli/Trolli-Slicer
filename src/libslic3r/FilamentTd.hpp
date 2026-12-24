#pragma once

#include <cstddef>

namespace Slic3r {

class DynamicPrintConfig;

// Trolli Slicer: how see-through filament i (0-based) is, its transmission distance in mm: what the user has entered, else what the
// maker gives for this color, else 0. A changed preset is looked up by its parent as well.
double filament_td(const DynamicPrintConfig &config, size_t i);
// The same, but 0 if the entered value belongs to a preset that another filament uses with another color: one of them is wrong.
double filament_td_for_hints(const DynamicPrintConfig &config, size_t i);

} // namespace Slic3r
