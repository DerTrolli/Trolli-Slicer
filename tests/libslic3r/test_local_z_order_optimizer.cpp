#include <catch2/catch_test_macros.hpp>

#include "libslic3r/LocalZOrderOptimizer.hpp"

using namespace Slic3r;

TEST_CASE("Local-Z bucket ordering starts with the active extruder when possible", "[LocalZ][GCode]")
{
    const std::vector<unsigned int> ordered =
        LocalZOrderOptimizer::order_bucket_extruders({1, 2}, 2, 1);

    REQUIRE(ordered == std::vector<unsigned int>{2, 1});
}

TEST_CASE("Local-Z pass groups keep a matching active extruder bucket first", "[LocalZ][GCode]")
{
    const std::vector<size_t> ordered =
        LocalZOrderOptimizer::order_pass_group({{1}, {2}}, 2);

    REQUIRE(ordered == std::vector<size_t>{1, 0});
}

TEST_CASE("Local-Z pass groups keep original order when no bucket matches the active extruder", "[LocalZ][GCode]")
{
    const std::vector<size_t> ordered =
        LocalZOrderOptimizer::order_pass_group({{1}, {2}, {3}}, 0);

    REQUIRE(ordered == std::vector<size_t>{0, 1, 2});
}

TEST_CASE("Local-Z chains release all passes of the next order together", "[LocalZ][GCode]")
{
    struct State { size_t order; bool ready = false; bool completed = false; };
    // two gradients on one layer: lower passes at two heights, then both upper passes at the top of the layer
    std::vector<State>        states{{2}, {0}, {2}, {1}};
    const std::vector<size_t> chain{1, 3, 0, 2};
    const auto                order_of = [&states](size_t idx) { return states[idx].order; };
    const auto                finish   = [&](size_t idx) {
        states[idx].ready     = false;
        states[idx].completed = true;
        LocalZOrderOptimizer::release_next_passes(chain, states, order_of);
    };
    const auto ready = [&states]() {
        std::vector<size_t> out;
        for (size_t i = 0; i < states.size(); ++i)
            if (states[i].ready)
                out.push_back(i);
        return out;
    };

    LocalZOrderOptimizer::release_next_passes(chain, states, order_of);
    REQUIRE(ready() == std::vector<size_t>{1});
    finish(1);
    REQUIRE(ready() == std::vector<size_t>{3});
    finish(3);
    REQUIRE(ready() == std::vector<size_t>{0, 2});
    finish(2);
    REQUIRE(ready() == std::vector<size_t>{0});
    finish(0);
    REQUIRE(ready().empty());
}
