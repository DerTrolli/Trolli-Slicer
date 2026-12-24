#include "FilamentTd.hpp"

#include "FilamentColorLibrary.hpp"
#include "PrintConfig.hpp"

#include <algorithm>
#include <cmath>

namespace Slic3r {

static double entered_td(const DynamicPrintConfig &config, size_t i)
{
    const auto *entered = config.option<ConfigOptionFloats>("filament_transmission_distance");
    if (entered == nullptr || i >= entered->values.size() || !std::isfinite(entered->values[i]))
        return 0.;
    return std::max(0., entered->values[i]);
}

double filament_td(const DynamicPrintConfig &config, size_t i)
{
    if (const double td = entered_td(config, i); td > 0.)
        return td;
    const auto *colours = config.option<ConfigOptionStrings>("filament_colour");
    const auto *names   = config.option<ConfigOptionStrings>("filament_settings_id");
    const auto *parents = config.option<ConfigOptionStrings>("inherits_group"); // of the process, the filaments, the printer
    if (colours == nullptr || i >= colours->values.size())
        return 0.;
    FilamentColorLibrary &library = FilamentColorLibrary::Instance();
    double                td      = 0.;
    if (names != nullptr && i < names->values.size())
        td = library.TransmissionDistance(names->values[i], colours->values[i]);
    if (td <= 0. && parents != nullptr && i + 1 < parents->values.size() && !parents->values[i + 1].empty())
        td = library.TransmissionDistance(parents->values[i + 1], colours->values[i]);
    return td;
}

double filament_td_for_hints(const DynamicPrintConfig &config, size_t i)
{
    if (entered_td(config, i) > 0.) {
        const auto *colours = config.option<ConfigOptionStrings>("filament_colour");
        const auto *names   = config.option<ConfigOptionStrings>("filament_settings_id");
        if (colours == nullptr || names == nullptr || i >= colours->values.size() || i >= names->values.size())
            return 0.;
        for (size_t k = 0; k < std::min(colours->values.size(), names->values.size()); ++k)
            if (k != i && names->values[k] == names->values[i] && colours->values[k] != colours->values[i])
                return 0.;
    }
    return filament_td(config, i);
}

} // namespace Slic3r
