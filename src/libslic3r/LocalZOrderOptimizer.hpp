#ifndef slic3r_LocalZOrderOptimizer_hpp_
#define slic3r_LocalZOrderOptimizer_hpp_

#include <algorithm>
#include <numeric>
#include <vector>

namespace Slic3r {
namespace LocalZOrderOptimizer {

inline bool bucket_contains_extruder(const std::vector<unsigned int> &extruders, int extruder_id)
{
    return extruder_id >= 0 &&
           std::find(extruders.begin(), extruders.end(), static_cast<unsigned int>(extruder_id)) != extruders.end();
}

inline std::vector<unsigned int> order_bucket_extruders(std::vector<unsigned int> extruders,
                                                        int                       current_extruder,
                                                        int                       preferred_last_extruder = -1)
{
    extruders.erase(std::unique(extruders.begin(), extruders.end()), extruders.end());
    if (extruders.empty())
        return extruders;

    if (current_extruder >= 0) {
        auto current_it = std::find(extruders.begin(), extruders.end(), static_cast<unsigned int>(current_extruder));
        if (current_it != extruders.end())
            std::rotate(extruders.begin(), current_it, extruders.end());
    }

    if (preferred_last_extruder >= 0 && extruders.size() > 1 && static_cast<int>(extruders.front()) != preferred_last_extruder) {
        auto preferred_it = std::find(extruders.begin() + 1, extruders.end(), static_cast<unsigned int>(preferred_last_extruder));
        if (preferred_it != extruders.end())
            std::rotate(preferred_it, preferred_it + 1, extruders.end());
    }

    return extruders;
}

inline std::vector<size_t> order_pass_group(const std::vector<std::vector<unsigned int>> &group_extruders, int current_extruder)
{
    std::vector<size_t> remaining(group_extruders.size());
    std::iota(remaining.begin(), remaining.end(), size_t(0));

    std::vector<size_t> ordered;
    ordered.reserve(group_extruders.size());

    int active_extruder = current_extruder;
    while (!remaining.empty()) {
        auto next_it = std::find_if(remaining.begin(), remaining.end(), [&](size_t idx) {
            return bucket_contains_extruder(group_extruders[idx], active_extruder);
        });
        if (next_it == remaining.end())
            next_it = remaining.begin();

        const size_t next_idx = *next_it;
        ordered.push_back(next_idx);

        const std::vector<unsigned int> ordered_bucket = order_bucket_extruders(group_extruders[next_idx], active_extruder);
        if (!ordered_bucket.empty())
            active_extruder = static_cast<int>(ordered_bucket.back());

        remaining.erase(next_it);
    }

    return ordered;
}

// Trolli Slicer: marks the next passes of a dependency chain as ready: all unfinished ones of the lowest order left. The
// passes of a mixed row all have an order of their own, so for them this is simply the next pass. Passes of gradients
// that print at the same height share one and may print in any sequence.
// `chain` holds indices into `states`, sorted by order_of(index).
template<typename PassStates, typename OrderOf>
inline void release_next_passes(const std::vector<size_t> &chain, PassStates &states, OrderOf order_of)
{
    const auto next = std::find_if(chain.begin(), chain.end(), [&states](size_t idx) { return !states[idx].completed; });
    if (next == chain.end())
        return;
    const size_t order = order_of(*next);
    for (auto it = next; it != chain.end() && order_of(*it) == order; ++it)
        if (!states[*it].completed)
            states[*it].ready = true;
}

// Trolli Slicer: the walls of a gradient print in two passes, then the infill of the layer in its own round. A pass that ends
// at the top of the layer has nothing above it in this layer, so it can wait for that round and print together with the infill
// of its filament: one tool change less for each filament. Not on the bed, where the walls come first together with the brim.
// `layer_extruders` are the filaments of the infill round. Used by the plan of the prime tower and by the G-code export,
// which have to agree. Removes from `extruders` what waits and returns it.
template<typename Plan>
inline std::vector<unsigned int> take_passes_for_infill_round(const Plan                      &plan,
                                                              double                           layer_print_z,
                                                              const std::vector<unsigned int> &layer_extruders,
                                                              std::vector<unsigned int>       &extruders)
{
    std::vector<unsigned int> waiting;
    if (!plan.gradient || plan.z_lo < 1e-4 || plan.z_hi < layer_print_z - 1e-4)
        return waiting;
    const auto first_waiting = std::stable_partition(extruders.begin(), extruders.end(), [&layer_extruders](unsigned int extruder_id) {
        return std::find(layer_extruders.begin(), layer_extruders.end(), extruder_id) == layer_extruders.end();
    });
    waiting.assign(first_waiting, extruders.end());
    extruders.erase(first_waiting, extruders.end());
    return waiting;
}

} // namespace LocalZOrderOptimizer
} // namespace Slic3r

#endif
