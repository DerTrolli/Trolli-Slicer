#ifndef slic3r_LocalZOrderOptimizer_hpp_
#define slic3r_LocalZOrderOptimizer_hpp_

#include <algorithm>
#include <functional>
#include <numeric>
#include <utility>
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

// Trolli Slicer, "Fewer tool changes in gradients": the lower filament of two is always the one with the lower number, see
// GradientCourse::ranked. So the lower passes print from the lowest number to the highest, and the infill round starts with the tool
// that is loaded and goes on from the highest number to the lowest, with which the next layer begins. Upwards in the lower passes,
// because there the thin end of a low number lies beside the high start of the next one.
// This is for layers where only gradients print before the infill round, not for the bed. Used by the plan of the prime tower and by
// the G-code export, which have to agree. `plan_of` gives the SubLayerPlan of an entry.
template<typename PassRefs, typename PlanOf>
inline bool use_ranked_order(const PassRefs &pass_refs, PlanOf plan_of)
{
    return !pass_refs.empty() && std::all_of(pass_refs.begin(), pass_refs.end(), [&plan_of](const auto &pass_ref) {
        const auto &plan = plan_of(pass_ref);
        return plan.gradient && plan.dependency_group != 0 && plan.z_lo >= 1e-4;
    });
}

// In one object all lower passes print from the lowest height to the highest, whatever filament they have. Where several gradients
// meet in it, that can turn the ranked order around, and then the layer takes two tool changes more. An upright gradient can help:
// its two filaments may change places in a layer, the shares stay the same.
struct RankedPass
{
    double       height; // of the lower pass
    unsigned int filament;
};

// Can these lower passes of one object print from the lowest filament number to the highest?
inline bool fits_ranked_order(std::vector<RankedPass> passes)
{
    std::sort(passes.begin(), passes.end(), [](const RankedPass &a, const RankedPass &b) { return a.height < b.height; });
    unsigned int highest_below = 0;
    for (size_t first = 0; first < passes.size();) {
        // passes at the same height print in any order
        unsigned int highest = highest_below;
        size_t       next    = first;
        for (; next < passes.size() && passes[next].height < passes[first].height + 1e-4; ++next) {
            if (passes[next].filament < highest_below)
                return false;
            highest = std::max(highest, passes[next].filament);
        }
        highest_below = highest;
        first         = next;
    }
    return true;
}

// `upright`: for every upright gradient its lower pass as it is and when its two filaments change places. Returns which of them have
// to change places, as few as possible, none if that does not help. `last_filament` must stay out of the lower passes.
inline std::vector<bool> turns_for_ranked_order(const std::vector<RankedPass>                        &others,
                                                const std::vector<std::pair<RankedPass, RankedPass>> &upright,
                                                unsigned int                                          last_filament)
{
    std::vector<bool> best(upright.size(), false);
    size_t            fewest = upright.size() + 1;
    for (unsigned int turned = 0; upright.size() <= 8 && turned < (1u << upright.size()); ++turned) {
        std::vector<RankedPass> passes = others;
        std::vector<bool>       turns(upright.size(), false);
        size_t                  count = 0;
        bool                    possible = true;
        for (size_t i = 0; i < upright.size(); ++i) {
            turns[i] = (turned >> i & 1) != 0;
            count += turns[i];
            passes.push_back(turns[i] ? upright[i].second : upright[i].first);
            possible &= !turns[i] || upright[i].second.filament != last_filament;
        }
        if (possible && count < fewest && fits_ranked_order(std::move(passes))) {
            fewest = count;
            best   = std::move(turns);
        }
    }
    return best;
}

inline int lowest_ready(const std::vector<unsigned int> &ready)
{
    return ready.empty() ? -1 : int(*std::min_element(ready.begin(), ready.end()));
}

inline std::vector<unsigned int> ranked_infill_round(std::vector<unsigned int> extruders, unsigned int loaded)
{
    std::sort(extruders.begin(), extruders.end(), std::greater<unsigned int>());
    const auto it = std::find(extruders.begin(), extruders.end(), loaded);
    if (it != extruders.end())
        std::rotate(extruders.begin(), it, it + 1);
    return extruders;
}

} // namespace LocalZOrderOptimizer
} // namespace Slic3r

#endif
