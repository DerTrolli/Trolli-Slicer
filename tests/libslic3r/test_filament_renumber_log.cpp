// Trolli Slicer: the undo/redo renumbering log.
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/FilamentRenumberLog.hpp"

#include <vector>

using namespace Slic3r;
using Settings = FilamentRenumberLog::Settings;

TEST_CASE("Renumbering log: nothing to replay", "[FilamentRenumberLog]")
{
    FilamentRenumberLog log;
    REQUIRE(log.size() == 0);
    REQUIRE(log.paint_since(0, 8).empty());
    log.add(std::vector<unsigned int>{0, 1, 2, 3}, true, Settings::All); // changes no number
    REQUIRE(log.paint_since(0, 8).empty());
    REQUIRE(log.extruder_since(0, 8).empty());
}

TEST_CASE("Renumbering log: a merge and a later deletion combine", "[FilamentRenumberLog]")
{
    FilamentRenumberLog log;
    // 4 physical + mixes 5, 6, 7. Mix 5 is merged into mix 6, which moves down to 5.
    log.add(std::vector<unsigned int>{0, 1, 2, 3, 4, 5, 5, 6}, true, Settings::Extruder);
    const size_t after_merge = log.size();
    // Physical filament 2 is deleted: 3, 4 and the mixes move down.
    log.add(std::vector<unsigned int>{0, 1, 0, 2, 3, 4, 5}, true, Settings::All);

    const std::vector<unsigned int> paint = log.paint_since(0, 8);
    REQUIRE(paint.size() == 9);
    REQUIRE(paint[1] == 1);
    REQUIRE(paint[2] == 0);
    REQUIRE(paint[4] == 3);
    REQUIRE(paint[5] == 4); // the merged mix follows its target
    REQUIRE(paint[6] == 4);
    REQUIRE(paint[7] == 5);

    // a snapshot taken between the two steps sees only the second one
    REQUIRE(log.paint_since(after_merge, 8)[5] == 4);
    REQUIRE(log.paint_since(after_merge, 8)[2] == 0);
    REQUIRE(log.paint_since(log.size(), 8).empty());
}

TEST_CASE("Renumbering log: painting and settings are replayed separately", "[FilamentRenumberLog]")
{
    FilamentRenumberLog log;
    log.add(std::vector<unsigned int>{0, 1, 3, 2}, true, Settings::None);
    log.add(std::vector<unsigned int>{0, 2, 1, 3}, false, Settings::Extruder);
    REQUIRE(log.paint_since(0, 3)[2] == 3);
    REQUIRE(log.paint_since(0, 3)[1] == 1);
    REQUIRE(log.extruder_since(0, 3)[1] == 2);
    REQUIRE(log.extruder_since(0, 3)[2] == 1);
    REQUIRE(log.features_since(0, 3).empty());
}
