// Trolli Slicer: infill with a filament of its own is not cut into the thin passes of the walls.
// From Snapmaker/OrcaSlicer PR 1369 (tests/fff_print/test_filament_role_default.cpp), AGPL-3.0.
#include <catch2/catch_test_macros.hpp>

#include "libslic3r/ExtrusionEntity.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/GCode/ToolOrdering.hpp" // needs Print.hpp before it

using namespace Slic3r;

namespace {

PrintRegionConfig region_config(int wall, int sparse_infill, int solid_infill)
{
    PrintRegionConfig config = PrintRegionConfig::defaults();
    config.wall_filament.value          = wall;
    config.sparse_infill_filament.value = sparse_infill;
    config.solid_infill_filament.value  = solid_infill;
    config.sparse_infill_density.value  = 15.;
    return config;
}

} // namespace

TEST_CASE("Thin passes only cut infill that has the filament of the walls", "[LocalZ][GCode]")
{
    // Filament 5 is a mix of 1 and 3.
    const PrintRegion own_sparse(region_config(5, 4, 5));
    CHECK_FALSE(local_z_infill_follows_wall(own_sparse, erInternalInfill));
    CHECK(local_z_infill_follows_wall(own_sparse, erSolidInfill));
    CHECK(local_z_infill_follows_wall(own_sparse, erTopSolidInfill));

    // The mix itself counts, not the tool it has in a layer.
    const PrintRegion own_solid(region_config(5, 5, 1));
    CHECK(local_z_infill_follows_wall(own_solid, erInternalInfill));
    CHECK_FALSE(local_z_infill_follows_wall(own_solid, erTopSolidInfill));
    const PrintRegion other_mix(region_config(5, 6, 5));
    CHECK_FALSE(local_z_infill_follows_wall(other_mix, erInternalInfill));

    // At 100 % the solid infill inside takes the filament of the sparse infill, the top surface does not.
    PrintRegionConfig full = region_config(5, 4, 5);
    full.sparse_infill_density.value = 100.;
    const PrintRegion dense(full);
    CHECK_FALSE(local_z_infill_follows_wall(dense, erSolidInfill));
    CHECK(local_z_infill_follows_wall(dense, erTopSolidInfill));

    // A region without a mix can still lie under a painted one.
    const PrintRegion plain(region_config(1, 1, 1));
    CHECK(local_z_infill_follows_wall(plain, erInternalInfill));
}
