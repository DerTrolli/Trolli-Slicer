#ifndef slic3r_PrinterMixing_hpp_
#define slic3r_PrinterMixing_hpp_

// Trolli Slicer: can this printer print mixed colors and gradients? They change the filament once or more in every layer.

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <sstream>
#include <string>

namespace Slic3r {

enum class MixingAbility {
    Tools,   // several nozzles
    Changer, // one nozzle, the filament is changed by the machine
    Unknown, // one nozzle, the preset does not say how the filament is changed
    ByHand,  // one nozzle, the printer stops and somebody changes the filament
    No       // both heads print the same (copy and mirror mode)
};

// `printer_name` is the printer model, the name of the preset may be added to it.
inline MixingAbility mixing_ability(size_t nozzles, bool manual_change, const std::string &change_gcode, const std::string &printer_name)
{
    auto upper = [](std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return char(std::toupper(c)); });
        return text;
    };
    const std::string name = upper(printer_name);
    if (name.find("COPY MODE") != std::string::npos || name.find("MIRROR MODE") != std::string::npos)
        return MixingAbility::No;
    if (nozzles > 1)
        return MixingAbility::Tools;
    if (manual_change)
        return MixingAbility::ByHand;

    bool               any_code = false;
    std::istringstream lines(upper(change_gcode));
    for (std::string line; std::getline(lines, line);) {
        line = line.substr(0, line.find(';'));
        // "{if ...}M600{endif}"
        for (size_t open; (open = line.find('{')) != std::string::npos;) {
            const size_t close = line.find('}', open);
            line.replace(open, close == std::string::npos ? close : close - open + 1, " ");
        }
        std::string word;
        std::istringstream(line) >> word;
        any_code |= !word.empty();
        for (const char *stop : {"M600", "M601", "M0", "M1", "M25", "M125", "M226", "PAUSE", "COLOR_CHANGE"})
            if (word == stop)
                return MixingAbility::ByHand;
    }
    return any_code ? MixingAbility::Changer : MixingAbility::Unknown;
}

// Mixed colors would not work or would need somebody beside the printer all the time.
inline bool can_mix_colors(MixingAbility ability) { return ability != MixingAbility::ByHand && ability != MixingAbility::No; }

} // namespace Slic3r

#endif // slic3r_PrinterMixing_hpp_
