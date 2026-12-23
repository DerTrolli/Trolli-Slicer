// Trolli Slicer: the two library halves of painted gradients, TriangleSelector::bake_ramp() and the mixed-filament
// "ladder" rows it paints with. The ramp maths alone also has a stand-alone check in trolli/tools/tests.
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "libslic3r/GradientBake.hpp"
#include "libslic3r/MixedFilament.hpp"
#include "libslic3r/TriangleMesh.hpp"
#include "libslic3r/TriangleSelector.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace Slic3r;
using Catch::Matchers::WithinAbs;

namespace {

// ---- baking ---------------------------------------------------------------

// Stands for "painted with the gradient brush, colour still to be worked out". Not one of the output states.
constexpr EnforcerBlockerType MARKER = EnforcerBlockerType(40);
constexpr double              CUBE_AREA = 600.; // mm2, 10 mm cube, mesh coordinates

struct BakedLeaf
{
    int                  state;
    std::array<Vec3f, 3> v;
};

std::vector<BakedLeaf> all_leaves(const TriangleSelector &selector)
{
    std::vector<BakedLeaf> leaves;
    for (int state = 0; state <= int(EnforcerBlockerType::ExtruderMax); ++state)
        selector.for_each_leaf_with_state(EnforcerBlockerType(state), [&leaves, state](const Vec3f &a, const Vec3f &b, const Vec3f &c) {
            leaves.push_back({state, {a, b, c}});
        });
    return leaves;
}

double total_area(const std::vector<BakedLeaf> &leaves)
{
    double area = 0.;
    for (const BakedLeaf &leaf : leaves) {
        const Vec3d e1 = (leaf.v[1] - leaf.v[0]).cast<double>();
        const Vec3d e2 = (leaf.v[2] - leaf.v[0]).cast<double>();
        area += 0.5 * e1.cross(e2).norm();
    }
    return area;
}

// A 10 mm cube with a ramp from filament 1 to filament 2 along world Z, from its lowest to its highest corner.
// Not repeating, so every bin has its own state and merged neighbours of one state stay inside one bin.
struct BakedCube
{
    const TriangleMesh  mesh = make_cube(10., 10., 10.);
    TriangleSelector    selector{mesh};
    const Transform3d   trafo;
    GradientBake::Ramp  ramp;
    double              s0 = std::numeric_limits<double>::max();
    double              s1 = std::numeric_limits<double>::lowest();

    explicit BakedCube(const Transform3d &mesh_to_world) : trafo(mesh_to_world)
    {
        ramp.stops = {1, 2};
        for (const auto &vertex : mesh.its.vertices) {
            s0 = std::min(s0, position(vertex));
            s1 = std::max(s1, position(vertex));
        }
        for (int facet = 0; facet < int(mesh.its.indices.size()); ++facet)
            selector.set_facet(facet, MARKER);
    }

    double position(const Vec3f &point) const
    {
        const Vec3d world = trafo * point.cast<double>();
        return world.z();
    }

    long long bin(double s) const { return GradientBake::bin(ramp, s, s0, s1); }

    // as with 4 physical filaments and one ladder: steps 1..7 are the virtual filaments 5..11
    EnforcerBlockerType state_of(long long b) const
    {
        const GradientBake::Step step = GradientBake::step_of_bin(ramp, b);
        return EnforcerBlockerType(step.is_pure() ? step.pure_filament() : 4u + unsigned(step.k));
    }

    bool bake(size_t max_splits)
    {
        return selector.bake_ramp(
            MARKER, trafo, 0.8f, [this](const Vec3f &point) { return position(point); }, [this](double s) { return bin(s); },
            [this](long long b) { return state_of(b); }, max_splits);
    }
};

void check_full_bake(const Transform3d &mesh_to_world, size_t min_states)
{
    BakedCube cube(mesh_to_world);
    REQUIRE(cube.bake(1000000));
    CHECK_FALSE(cube.selector.has_facets(MARKER));

    const std::vector<BakedLeaf> leaves = all_leaves(cube.selector);
    REQUIRE(leaves.size() > cube.mesh.its.indices.size()); // it did subdivide
    CHECK_THAT(total_area(leaves), WithinAbs(CUBE_AREA, 1e-2));

    // every leaf has the colour of the bin at its centre (either one if the centre sits on a boundary)
    constexpr double tolerance = 1e-4;
    size_t           wrong     = 0;
    std::set<int>    states;
    for (const BakedLeaf &leaf : leaves) {
        const double s     = (cube.position(leaf.v[0]) + cube.position(leaf.v[1]) + cube.position(leaf.v[2])) / 3.;
        const auto   state = EnforcerBlockerType(leaf.state);
        if (state != cube.state_of(cube.bin(s - tolerance)) && state != cube.state_of(cube.bin(s + tolerance)))
            ++wrong;
        states.insert(leaf.state);
    }
    CHECK(wrong == 0u);
    CHECK(states.size() >= min_states);
}

Transform3d tilted()
{
    Transform3d t = Transform3d::Identity();
    t.rotate(Eigen::AngleAxisd(0.7, Vec3d(1., 0.4, 0.2).normalized()));
    return t;
}

// ---- ladder rows ----------------------------------------------------------

using LadderIds     = std::vector<std::array<unsigned int, GradientBake::STEPS - 1>>;
using FilamentPairs = std::vector<std::pair<unsigned int, unsigned int>>;

constexpr size_t ROWS_PER_PAIR = GradientBake::STEPS - 1;

const std::vector<std::string> FOUR_COLOURS = {"#E02020", "#2040E0", "#20A040", "#F0D020"};

} // namespace

TEST_CASE("Gradient bake replaces every marker on a cube", "[TriangleSelector][Gradient]")
{
    SECTION("as modelled") { check_full_bake(Transform3d::Identity(), 9); }
    SECTION("rotated") { check_full_bake(tilted(), 7); }
    SECTION("scaled differently per axis and rotated")
    {
        Transform3d t = tilted();
        t.scale(Vec3d(3., 1., 0.5));
        check_full_bake(t, 7);
    }
}

TEST_CASE("Gradient bake that runs out of splits leaves no marker", "[TriangleSelector][Gradient]")
{
    BakedCube cube(Transform3d::Identity());
    CHECK_FALSE(cube.bake(3));
    CHECK_FALSE(cube.selector.has_facets(MARKER));
    CHECK_THAT(total_area(all_leaves(cube.selector)), WithinAbs(CUBE_AREA, 1e-2));
}

TEST_CASE("Gradient bake leaves other paint alone", "[TriangleSelector][Gradient]")
{
    BakedCube cube(Transform3d::Identity());
    cube.selector.set_facet(0, EnforcerBlockerType::Extruder3);
    REQUIRE(cube.bake(1000000));

    std::vector<BakedLeaf> others = all_leaves(cube.selector);
    others.erase(std::remove_if(others.begin(), others.end(),
                                [](const BakedLeaf &leaf) { return leaf.state != int(EnforcerBlockerType::Extruder3); }),
                 others.end());
    CHECK(others.size() == 1u);
    CHECK_THAT(total_area(others), WithinAbs(50., 1e-3));
}

TEST_CASE("Gradient ladder rows are created once", "[MixedFilament][Gradient]")
{
    const FilamentPairs  pairs{{2, 4}};
    MixedFilamentManager manager;
    LadderIds            ids;
    bool                 added = false;
    CHECK_FALSE(manager.find_ladder_rows(pairs, 4, ids));
    REQUIRE(manager.ensure_ladder_rows(pairs, FOUR_COLOURS, ids, added));
    CHECK(added);
    REQUIRE(ids.size() == 1);
    REQUIRE(manager.mixed_filaments().size() == ROWS_PER_PAIR);
    CHECK_FALSE(manager.is_ladder(2, 4));

    for (int k = 1; k < GradientBake::STEPS; ++k) {
        INFO("step " << k);
        const unsigned int id = ids[0][size_t(k - 1)];
        CHECK(id == 4u + unsigned(k));
        CHECK(manager.is_ladder(id, 4));
        const MixedFilament &row = manager.mixed_filaments()[size_t(k - 1)];
        CHECK(row.component_a == 2u);
        CHECK(row.component_b == 4u);
        CHECK(row.manual_pattern == GradientBake::ladder_pattern(k));
        // k of every STEPS layers print the second filament
        int second = 0;
        for (int layer = 0; layer < GradientBake::STEPS; ++layer) {
            const unsigned int filament = manager.resolve(id, 4, layer);
            CHECK(filament == (GradientBake::THRESHOLD[size_t(layer)] < k ? 4u : 2u));
            second += filament == 4u ? 1 : 0;
        }
        CHECK(second == k);
    }

    LadderIds found;
    CHECK(manager.find_ladder_rows(pairs, 4, found));
    CHECK(found == ids);

    const std::vector<MixedFilament> rows = manager.mixed_filaments();
    LadderIds                        again;
    REQUIRE(manager.ensure_ladder_rows(pairs, FOUR_COLOURS, again, added));
    CHECK_FALSE(added);
    CHECK(again == ids);
    CHECK(manager.mixed_filaments() == rows);
}

TEST_CASE("Gradient ladder rows are refused when they cannot be made", "[MixedFilament][Gradient]")
{
    MixedFilamentManager manager;
    LadderIds            ids;
    bool                 added = true;

    for (const FilamentPairs &bad : {FilamentPairs{{1, 1}}, FilamentPairs{{2, 1}}, FilamentPairs{{1, 5}}, FilamentPairs{{0, 1}}}) {
        CHECK_FALSE(manager.ensure_ladder_rows(bad, FOUR_COLOURS, ids, added));
        CHECK_FALSE(added);
        CHECK(manager.mixed_filaments().empty());
    }

    // 8 physical filaments and 9 ladders of 7 rows are more than the 64 filaments a project can hold
    const std::vector<std::string> eight_colours(8, "#808080");
    const FilamentPairs            many{{1, 2}, {1, 3}, {1, 4}, {1, 5}, {1, 6}, {1, 7}, {1, 8}, {2, 3}, {2, 4}};
    CHECK_FALSE(manager.ensure_ladder_rows(many, eight_colours, ids, added));
    CHECK_FALSE(added);
    CHECK(manager.mixed_filaments().empty());
}

TEST_CASE("Gradient ladder rows survive saving and loading", "[MixedFilament][Gradient]")
{
    const FilamentPairs  pairs{{1, 2}, {2, 3}};
    MixedFilamentManager manager;
    LadderIds            ids;
    bool                 added = false;
    REQUIRE(manager.ensure_ladder_rows(pairs, FOUR_COLOURS, ids, added));

    const std::string    serialized = manager.serialize_custom_entries();
    MixedFilamentManager loaded;
    loaded.load_custom_entries(serialized, FOUR_COLOURS);
    REQUIRE(loaded.mixed_filaments().size() == 2 * ROWS_PER_PAIR);

    for (size_t i = 0; i < loaded.mixed_filaments().size(); ++i) {
        INFO("row " << i);
        const MixedFilament &before = manager.mixed_filaments()[i];
        const MixedFilament &after  = loaded.mixed_filaments()[i];
        CHECK(after.ui_mode == GradientBake::LADDER_UI_MODE);
        CHECK(after.manual_pattern == before.manual_pattern);
        CHECK(after.component_a == before.component_a);
        CHECK(after.component_b == before.component_b);
        CHECK(after.stable_id == before.stable_id);
        CHECK(after.enabled);
        CHECK_FALSE(after.deleted);
    }

    LadderIds loaded_ids;
    REQUIRE(loaded.ensure_ladder_rows(pairs, FOUR_COLOURS, loaded_ids, added));
    CHECK_FALSE(added);
    CHECK(loaded_ids == ids);
}

TEST_CASE("Gradient ladder rows follow the removal of another filament", "[MixedFilament][Gradient]")
{
    // 1 sits below the pair 2+4 (and '1' also is a pattern token), 3 sits between its two filaments
    for (const unsigned int removed : {1u, 3u}) {
        INFO("removed filament " << removed);
        MixedFilamentManager manager;
        LadderIds            ids;
        bool                 added = false;
        REQUIRE(manager.ensure_ladder_rows(FilamentPairs{{2, 4}}, FOUR_COLOURS, ids, added));
        const std::vector<MixedFilament> before = manager.mixed_filaments();

        manager.remove_physical_filament(removed);
        REQUIRE(manager.mixed_filaments().size() == ROWS_PER_PAIR);

        const unsigned int    a = removed == 1u ? 1u : 2u;
        std::set<std::string> patterns;
        for (size_t i = 0; i < ROWS_PER_PAIR; ++i) {
            const MixedFilament &row = manager.mixed_filaments()[i];
            CHECK(row.component_a == a);
            CHECK(row.component_b == 3u);
            CHECK(row.manual_pattern == before[i].manual_pattern);
            CHECK(row.stable_id == before[i].stable_id);
            CHECK(row.ui_mode == GradientBake::LADDER_UI_MODE);
            patterns.insert(row.manual_pattern);
        }
        CHECK(patterns.size() == ROWS_PER_PAIR);

        // the shifted pair is still recognised, nothing is appended for it
        std::vector<std::string> colours = FOUR_COLOURS;
        colours.erase(colours.begin() + (removed - 1));
        REQUIRE(manager.ensure_ladder_rows(FilamentPairs{{a, 3u}}, colours, ids, added));
        CHECK_FALSE(added);
        CHECK(ids[0][0] == 4u);

        // removing one of the pair takes its whole ladder away
        manager.remove_physical_filament(3);
        CHECK(manager.mixed_filaments().empty());
    }
}
