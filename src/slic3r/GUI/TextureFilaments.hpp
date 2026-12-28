#ifndef slic3r_TextureFilaments_hpp_
#define slic3r_TextureFilaments_hpp_

// Trolli Slicer: the texture tool of OrcaSlicer colours a relief with filaments and mixes of two filaments. OrcaSlicer keeps a
// mix as a filament of its own in the project; here it is a row of "Mixed Filaments". Everything the tool needs to know about
// them goes through these functions, so that its own files stay close to the original.

#include <string>
#include <vector>

#include "libslic3r/Color.hpp"

namespace Slic3r::GUI::TextureFilaments {

// Filaments are counted from 0 here: first the real ones, then the mixes in the order of the list.

// The real filaments only: a mix can not be mixed again.
std::vector<ColorRGBA> physical_colors();
// How many mixes can still be added.
int                    free_slots();
// Changes whenever a mix is added, removed or edited.
std::vector<std::string> mixes_signature();
// The colour the list shows for `percent_a` of one and the rest of the other colour ("#RRGGBB").
std::string            mix_color(const std::string &hex_a, const std::string &hex_b, int percent_a);
// The mix of these two real filaments in this ratio, -1 if there is none.
int                    find_mix(int filament_a, int filament_b, int percent_a);
// The same, but adds it if it is missing. -1 if there is no room for it, or if the user keeps "smoother slopes" instead, which
// does not work together with mixes.
int                    ensure_mix(int filament_a, int filament_b, int percent_a);

} // namespace Slic3r::GUI::TextureFilaments

#endif // slic3r_TextureFilaments_hpp_
