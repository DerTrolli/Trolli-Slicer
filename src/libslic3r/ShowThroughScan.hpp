#pragma once
#include "ShowThrough.hpp"

namespace Slic3r {

class Print;

// Trolli Slicer: where another filament shows through the walls and faces of a sliced plate. `plastics` by physical filament.
// Only reads. Call it when slicing is done and stopped. Empty if no filament of the plate is see-through enough.
std::vector<ShowThrough::Look> show_through_hints(const Print &print, const std::vector<ShowThrough::Plastic> &plastics);

} // namespace Slic3r
