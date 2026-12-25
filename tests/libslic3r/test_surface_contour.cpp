#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "libslic3r/GCode/SurfaceContour.hpp"
#include "libslic3r/TriangleMesh.hpp"

using namespace Slic3r;
using Catch::Matchers::WithinAbs;

static indexed_triangle_set block(double x, double y, double z, double z_at_x0, double z_at_x1)
{
    indexed_triangle_set its = its_make_cube(x, y, 1.);
    for (Vec3f& v : its.vertices)
        v.z() = v.z() > 0.5f ? float(z + (v.x() > 0.5f ? z_at_x1 : z_at_x0)) : float(z);
    return its;
}

TEST_CASE("Model surface above a point", "[SurfaceContour]")
{
    const ModelSurface one({block(10., 10., 0., 2., 4.)});
    const auto         hit = one.top_above(5.1, 4.9, 1.);
    REQUIRE(hit);
    CHECK_THAT(hit->z, WithinAbs(3.02, 1e-4));
    CHECK_THAT(hit->slope, WithinAbs(std::atan(0.2), 1e-4));
    CHECK(!one.top_above(-1., 5., 1.));
    CHECK(!one.top_above(5.1, 4.9, 3.5)); // above the block
    CHECK(!one.top_above(5.1, 4.9, -1.)); // sees the underside

    // the top of the first is inside the second, the third stands on the second, the fourth starts after a gap
    const ModelSurface many({block(10., 10., 0., 3., 3.), block(10., 10., 2., 3., 3.), block(10., 10., 5., 1., 1.), block(10., 10., 7., 1., 1.)});
    const auto         top = many.top_above(5.1, 4.9, 1.);
    REQUIRE(top);
    CHECK_THAT(top->z, WithinAbs(6., 1e-4));
}

TEST_CASE("Nozzle height on a slope", "[SurfaceContour]")
{
    const SurfaceContourLimits limits{0.2, 0.05, 35.};
    const double               flat = 0.1, steep = 40. * M_PI / 180.;
    CHECK_THAT(surface_contour_offset(limits, erTopSolidInfill, 0.42, -0.1, flat), WithinAbs(-0.1, 1e-9));
    CHECK(surface_contour_offset(limits, erTopSolidInfill, 0.42, 0.04, flat) == 0.); // never above the layer
    CHECK_THAT(surface_contour_offset(limits, erIroning, 0.42, -0.19, flat), WithinAbs(-0.15, 1e-9)); // not into the top lines
    CHECK(surface_contour_offset(limits, erExternalPerimeter, 0.42, 0.04, flat) == 0.);
    CHECK_THAT(surface_contour_offset(limits, erPerimeter, 0.42, -0.19, flat), WithinAbs(-0.15, 1e-9)); // never thinner than min_z
    CHECK(surface_contour_offset(limits, erTopSolidInfill, 0.42, 0.09, flat) == 0.);                    // another layer comes on top
    CHECK(surface_contour_offset(limits, erTopSolidInfill, 0.42, -0.3, flat) == 0.);
    CHECK_THAT(surface_contour_offset(limits, erExternalPerimeter, 0.42, 0., steep), WithinAbs(-0.21 * std::sin(steep), 1e-9));
    CHECK(surface_contour_offset({0.2, 0.05, 0.}, erExternalPerimeter, 0.42, 0., steep) == 0.);
}

TEST_CASE("Heights of printed lines", "[SurfaceContour]")
{
    PrintedHeights printed;
    for (int i = 0; i <= 50; ++i)
        printed.add(Vec2d(-1. + 0.1 * i, 2.), -0.1, 0.2);
    CHECK(printed.at(Vec2d(1., 2.), -0.15) == -0.15); // the line does not count while it is being printed
    printed.settle();
    CHECK_THAT(printed.at(Vec2d(1., 2.), -0.15), WithinAbs(-0.1, 1e-6));
    CHECK_THAT(printed.at(Vec2d(-0.5, 2.15), -0.15), WithinAbs(-0.1, 1e-6));
    CHECK(printed.at(Vec2d(1., 2.42), -0.15) == -0.15); // the next line has room
    printed.add(Vec2d(1., 2.), 0., 0.2);
    printed.settle();
    CHECK(printed.at(Vec2d(1., 2.), -0.15) == 0.);
    CHECK_THAT(printed.at(Vec2d(2., 2.), -0.05), WithinAbs(-0.05, 1e-6)); // lower lines do not matter
}

TEST_CASE("Few pieces for many heights", "[SurfaceContour]")
{
    std::vector<std::pair<size_t, double>> ends;
    merge_contour_heights({0., 0., 0., 0.}, 0.002, ends);
    CHECK(ends == std::vector<std::pair<size_t, double>>{{3, 0.}});
    merge_contour_heights({0., -0.1, -0.2, -0.2, -0.2}, 0.002, ends);
    REQUIRE(ends.size() == 2);
    CHECK(ends[0].first == 2);

    std::vector<double> bow;
    for (int i = 0; i <= 200; ++i)
        bow.emplace_back(-0.2 * std::sin(i * M_PI / 200.));
    merge_contour_heights(bow, 0.002, ends);
    CHECK(ends.size() < 20);
    CHECK(ends.back().first == 200);
    size_t from = 0;
    double worst = 0.;
    for (const auto& [to, height] : ends) {
        for (size_t i = from; i <= to; ++i)
            worst = std::max(worst, std::abs(bow[from] + (height - bow[from]) * double(i - from) / double(to - from) - bow[i]));
        from = to;
    }
    CHECK(worst <= 0.002 + 1e-12);
}
