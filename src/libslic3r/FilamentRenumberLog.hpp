#pragma once

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

namespace Slic3r {

// Trolli Slicer. Painting and object settings refer to filaments by number, and deleting, merging or adding filaments
// (mixed ones included) renumbers them. That is not an undo step, so every renumbering applied to the model is noted
// here, and undo/redo replays on the restored model the ones its snapshot has not seen.
class FilamentRenumberLog
{
public:
    // which object, part and height range settings were renumbered along with (or instead of) the painting
    enum class Settings { None, Extruder, All };

    // new_ids[old] = new, 0 = that filament is gone. Ids past the end keep their number.
    template<class Map> void add(const Map &new_ids, bool paint, Settings settings)
    {
        Entry entry{ {}, paint, settings };
        entry.new_ids.reserve(new_ids.size());
        for (size_t i = 0; i < new_ids.size(); ++i)
            entry.new_ids.push_back(static_cast<unsigned int>(new_ids[i]));
        m_entries.push_back(std::move(entry));
    }

    // the number a snapshot remembers
    size_t size() const { return m_entries.size(); }

    // The renumberings noted after `seen`, combined into one table for the ids 0..max_id. Empty when nothing changes.
    std::vector<unsigned int> paint_since(size_t seen, size_t max_id) const
    {
        return combine(seen, max_id, [](const Entry &e) { return e.paint; });
    }
    // the "extruder" setting
    std::vector<unsigned int> extruder_since(size_t seen, size_t max_id) const
    {
        return combine(seen, max_id, [](const Entry &e) { return e.settings != Settings::None; });
    }
    // wall, infill and support filament settings
    std::vector<unsigned int> features_since(size_t seen, size_t max_id) const
    {
        return combine(seen, max_id, [](const Entry &e) { return e.settings == Settings::All; });
    }

private:
    struct Entry
    {
        std::vector<unsigned int> new_ids;
        bool                      paint;
        Settings                  settings;
    };

    template<class Applies> std::vector<unsigned int> combine(size_t seen, size_t max_id, Applies applies) const
    {
        std::vector<unsigned int> out(max_id + 1);
        for (size_t id = 0; id <= max_id; ++id)
            out[id] = static_cast<unsigned int>(id);
        bool changed = false;
        for (size_t i = std::min(seen, m_entries.size()); i < m_entries.size(); ++i) {
            const Entry &entry = m_entries[i];
            if (!applies(entry))
                continue;
            for (size_t id = 1; id <= max_id; ++id) {
                const unsigned int current = out[id];
                if (current != 0 && current < entry.new_ids.size() && entry.new_ids[current] != current) {
                    out[id] = entry.new_ids[current];
                    changed = true;
                }
            }
        }
        if (!changed)
            out.clear();
        return out;
    }

    std::vector<Entry> m_entries;
};

// One log per program run, like the undo history it serves.
inline FilamentRenumberLog &filament_renumber_log()
{
    static FilamentRenumberLog log;
    return log;
}

} // namespace Slic3r
